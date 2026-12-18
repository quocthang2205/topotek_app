// Bám mục tiêu trên GUI: quay về phía vật theo hình đang thấy, và mọi đường kết thúc đều làm gimbal dừng.
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QTimer>

#include "gui_rig.h"
#include "target-tracker.h"
#include "test_support.h"
#include "track_scene.h"

namespace {

using test::GuiRig;

struct Rates {
    int yaw = 0;
    int pitch = 0;
};

// Vật đứng yên trong hình nên lệnh quay phải giữ nguyên dấu cho tới khi bám kết thúc.
struct TrackRig : GuiRig {
    QPointF target{0.7, 0.65};
    bool covered = false;
    QTimer camera;

    explicit TrackRig(topotek::fake::Options options = {}) : GuiRig(options) {
        connectGimbal();
        QObject::connect(&camera, &QTimer::timeout, [this] {
            emit window.video()->pipeline()->frameReady(test::scene(target, covered, {640, 360}));
        });
        camera.start(33);
        QTest::qWait(150);
    }
    ~TrackRig() { camera.stop(); }

    QPushButton* control(const char* name) { return window.findChild<QPushButton*>(name); }
    QString state() { return window.findChild<QLabel*>("trackState")->text(); }

    void tap(const QPointF& at) {
        VideoWidget* video = window.video();
        const bool flipped = video->isFlipped();
        const QPointF shown = flipped ? QPointF(1 - at.x(), 1 - at.y()) : at;
        const QSizeF picture = QSizeF(640, 360).scaled(video->size(), Qt::KeepAspectRatio);
        QTest::mouseClick(video, Qt::LeftButton, {},
                          QPoint(qRound((video->width() - picture.width()) / 2 + shown.x() * picture.width()),
                                 qRound((video->height() - picture.height()) / 2 + shown.y() * picture.height())));
    }

    std::vector<Rates> ratesSince(std::size_t from) {
        std::vector<Rates> out;
        const auto all = received();
        for (std::size_t i = from; i < all.size(); ++i) {
            if (all[i].rfind("GSM ", 0) == 0) {
                const auto value = [&](std::size_t at) {
                    return static_cast<int>(static_cast<std::int8_t>(std::stoi(all[i].substr(at, 2), nullptr, 16)));
                };
                out.push_back({value(4), value(6)});
            }
        }
        return out;
    }

    // Bật chế độ, chạm vào vật và chờ tới khi gimbal thật sự được lệnh quay. Trả số gói trước lúc chạm.
    std::size_t track() {
        if (!control("trackTarget")->isChecked()) {
            control("trackTarget")->click();
            QTest::qWait(50);
        }
        const std::size_t before = settledCount();
        tap(target);
        CHECK(test::pumpUntil([&] {
            const auto rates = ratesSince(before);
            return !rates.empty() && (rates.back().yaw || rates.back().pitch);
        }));
        return before;
    }

    bool standsStill(std::size_t from) {
        const Rates last = ratesSince(from).back();
        return last.yaw == 0 && last.pitch == 0;
    }

    bool quietAfterStop(std::size_t from) {
        if (!sawSince(from, "PTZ 00")) {
            return false;
        }
        const std::size_t settled = settledCount();
        QTest::qWait(400);
        return ratesSince(settled).empty();
    }
};

}  // namespace

TEST_CASE(offByDefaultAndBlackBorderSendsNothing) {
    TrackRig rig;
    CHECK(!rig.control("trackTarget")->isChecked());
    CHECK(!rig.window.findChild<QWidget*>("trackOverlay")->isVisible());
    const std::size_t before = rig.settledCount();
    rig.tap(rig.target);
    QTest::qWait(300);
    CHECK(rig.ratesSince(before).empty());
    rig.control("trackTarget")->click();
    QTest::qWait(50);
    QTest::mouseClick(rig.window.video(), Qt::LeftButton, {}, QPoint(rig.window.video()->width() / 2, 2));
    QTest::qWait(300);
    CHECK(rig.ratesSince(before).empty());
}

TEST_CASE(turnsTowardsTheTargetInEveryQuadrant) {
    for (const QPointF& at : {QPointF(0.7, 0.7), QPointF(0.3, 0.7), QPointF(0.7, 0.3), QPointF(0.3, 0.3)}) {
        TrackRig rig;
        rig.target = at;
        QTest::qWait(100);
        const Rates rates = rig.ratesSince(rig.track()).back();
        CHECK((rates.yaw > 0) == (at.x() > 0.5) && rates.yaw != 0);
        CHECK((rates.pitch > 0) == (at.y() > 0.5) && rates.pitch != 0);
    }
}

TEST_CASE(flippedPictureAndInvertBoxesChangeTheDirection) {
    TrackRig flipped;
    flipped.control("flipVideo")->click();
    const Rates turned = flipped.ratesSince(flipped.track()).back();
    CHECK(turned.yaw < 0 && turned.pitch < 0);
    flipped.control("flipVideo")->click();  // app nhớ nút này, trả lại để test sau không bị ảnh hưởng

    TrackRig inverted;
    inverted.window.findChild<QCheckBox*>("invertYaw")->setChecked(true);
    const Rates yawOnly = inverted.ratesSince(inverted.track()).back();
    CHECK(yawOnly.yaw < 0 && yawOnly.pitch > 0);
}

TEST_CASE(speedIsLimitedAndRepeated) {
    TrackRig rig;
    rig.window.findChild<QSpinBox*>("trackSpeed")->setValue(3);
    const std::size_t from = rig.track();
    QTest::qWait(1000);
    const auto rates = rig.ratesSince(from);
    CHECK(rates.size() >= 6 && rates.size() <= 16);
    for (const Rates& rate : rates) {
        CHECK(std::abs(rate.yaw) <= 3 && std::abs(rate.pitch) <= 3);
    }
}

TEST_CASE(everyUserEndingStopsTheGimbal) {
    for (const char* name : {"trackStop", "trackTarget", "stopAll", "touchMove", "videoOff", "connect", "disconnect"}) {
        TrackRig rig;
        rig.track();
        const std::size_t before = rig.received().size();
        rig.control(name)->click();
        CHECK(rig.quietAfterStop(before));
    }
}

TEST_CASE(frozenVideoPausesThenResumesWithoutAnotherTap) {
    TrackRig rig;
    const std::size_t from = rig.track();
    rig.camera.stop();
    CHECK(test::pumpUntil([&] { return rig.standsStill(from); }));
    CHECK(rig.state().contains("đứng chờ"));
    rig.camera.start(33);
    CHECK(test::pumpUntil([&] { return !rig.standsStill(from); }));
}

TEST_CASE(coveredTargetPausesThenResumesWithoutAnotherTap) {
    TrackRig rig;
    const std::size_t from = rig.track();
    rig.covered = true;
    CHECK(test::pumpUntil([&] { return rig.standsStill(from); }));
    QTest::qWait(3000);
    CHECK(rig.standsStill(from));
    CHECK(rig.state().contains("đứng chờ"));
    rig.covered = false;
    CHECK(test::pumpUntil([&] { return !rig.standsStill(from); }));
    CHECK(rig.ratesSince(from).back().yaw > 0);
}

TEST_CASE(pipelineErrorRetriesButVideoOffEndsTracking) {
    TrackRig rig;
    VideoPipeline* pipeline = rig.window.video()->pipeline();
    pipeline->setTimings(1500, 10000);  // đủ thưa để lần lỗi sau không xóa hình đúng lúc đang chạm
    rig.window.video()->startPipeline("nosuchelement ! appsink name=sink");
    CHECK(test::pumpUntil([&] { return rig.window.video()->status().startsWith("video lỗi"); }));
    CHECK(test::pumpUntil([&] { return !rig.window.video()->frame().isNull(); }));
    const std::size_t from = rig.track();
    rig.camera.stop();
    CHECK(test::pumpUntil([&] { return rig.window.video()->frame().isNull(); }));
    CHECK(test::pumpUntil([&] { return rig.standsStill(from); }));
    CHECK(rig.state().contains("đứng chờ"));
    rig.camera.start(33);
    CHECK(test::pumpUntil([&] { return !rig.standsStill(from); }));
    const std::size_t before = rig.received().size();
    rig.control("videoOff")->click();
    CHECK(rig.quietAfterStop(before));
}

TEST_CASE(stopAfterLongHiddenTargetStopsRotationAndTheSession) {
    TrackRig rig;
    const std::size_t from = rig.track();
    rig.covered = true;
    CHECK(test::pumpUntil([&] { return rig.standsStill(from); }));
    QTest::qWait(1200);
    CHECK(rig.standsStill(from));
    const std::size_t before = rig.received().size();
    rig.control("stopAll")->click();
    CHECK(rig.quietAfterStop(before));
    CHECK(rig.state().contains("dừng"));
}

TEST_CASE(tappingElsewhereMovesTheLock) {
    TrackRig rig;
    const std::size_t from = rig.track();
    CHECK(rig.ratesSince(from).back().yaw > 0);
    rig.tap({0.2, 0.3});  // hoa văn nền ở phía đối diện
    CHECK(test::pumpUntil([&] { return rig.ratesSince(from).back().yaw < 0; }));
}

// Vật trong rig đứng yên trên màn hình: đúng như khung dính vào chữ OSD trong khi gimbal quay thật.
TEST_CASE(boxStuckToTheScreenStopsTheGimbal) {
    topotek::fake::Options options;
    options.model.rateSeconds = 0.1;
    TrackRig rig(options);
    const std::size_t from = rig.track();
    CHECK(rig.sawSince(from, "PTZ 00", 6000));
    CHECK(rig.state().contains("dính"));
    const std::size_t settled = rig.settledCount();
    QTest::qWait(400);
    CHECK(rig.ratesSince(settled).empty());
}

TEST_CASE(slowlyMovingTargetDoesNotTriggerTheScreenStuckStop) {
    topotek::fake::Options options;
    options.model.rateSeconds = 0.1;
    TrackRig rig(options);
    const std::size_t from = rig.track();
    QTimer motion;
    QObject::connect(&motion, &QTimer::timeout, [&] {
        rig.target.rx() += 0.002;
        if (rig.target.x() > 0.78) {
            rig.target.setX(0.62);
        }
    });
    motion.start(33);
    QTest::qWait(3200);
    // Vật đang tự di chuyển trên hình phải làm mới mốc, không bị kết luận là chữ đứng yên.
    CHECK(!rig.state().contains("dính"));
    CHECK(!rig.ratesSince(from).empty());
}

TEST_CASE(secondSessionWaitsForItsOwnFreshAngle) {
    topotek::fake::Options options;
    options.delay = std::chrono::milliseconds(500);
    TrackRig rig(options);
    rig.control("trackTarget")->click();
    QTest::qWait(50);
    rig.tap(rig.target);
    CHECK(rig.sawSince(0, "GIC 00"));
    rig.window.controller()->send("goto", [](topotek::Gimbal& g) {
        topotek::MoveOptions move;
        move.force = true;
        return g.goTo(0.0, 115.0, std::nullopt, move);
    });
    const std::size_t second = rig.settledCount();
    rig.tap(rig.target);
    CHECK(test::pumpUntil([&] {
        const auto rates = rig.ratesSince(second);
        return !rates.empty() && (rates.back().yaw || rates.back().pitch);
    }, 1800));
    // Phiên mới ở pitch > 90 phải đợi góc mới của chính nó; góc trả muộn từ phiên trước sẽ quay yaw sai chiều.
    CHECK(rig.ratesSince(second).back().yaw < 0);
}

TEST_CASE(stopWhileAngleReadIsPendingCannotRestartTracking) {
    topotek::fake::Options options;
    options.delay = std::chrono::milliseconds(500);
    TrackRig rig(options);
    rig.control("trackTarget")->click();
    QTest::qWait(50);
    rig.tap(rig.target);
    CHECK(rig.sawSince(0, "GIC 00"));
    rig.control("stopAll")->click();
    const std::size_t stopped = rig.settledCount();
    QTest::qWait(700);
    CHECK(rig.ratesSince(stopped).empty());
    CHECK(rig.state().contains("dừng"));
}

TEST_CASE(lookingPastStraightDownReversesYaw) {
    TrackRig rig;
    rig.window.controller()->send("goto", [](topotek::Gimbal& g) {
        topotek::MoveOptions move;
        move.force = true;
        return g.goTo(0.0, 115.0, std::nullopt, move);
    });
    QTest::qWait(100);
    CHECK(rig.ratesSince(rig.track()).back().yaw < 0);  // vật ở bên phải
}

// Gói hỏi trạng thái 2 s một lần của "Tự kết nối" và các lệnh không lái gimbal không được làm mất phiên bám: mất mà không
// gửi dừng thì gimbal giữ tốc độ cuối và quay tới hết tầm.
TEST_CASE(trackingSurvivesHeartbeatAndNonSteeringCommands) {
    TrackRig rig;
    const std::size_t from = rig.track();
    auto* controller = rig.window.controller();
    const auto stillTracking = [&] {
        const std::size_t now = rig.received().size();
        return rig.state().contains("ĐANG BÁM") && test::pumpUntil([&] { return !rig.ratesSince(now).empty(); }, 1000);
    };
    controller->send("hỏi", [](topotek::Gimbal& g) { return g.raw("G2rPA200"); }, true);
    QTest::qWait(300);
    CHECK(stillTracking());
    controller->send("iso", [](topotek::Gimbal& g) { return g.iso(1); });
    controller->send("chế độ yaw", [](topotek::Gimbal& g) { return g.yawMode(topotek::YawMode::Follow); });
    controller->send("lệnh thô", [](topotek::Gimbal& g) { return g.raw("D2wIMG00"); });
    QTest::qWait(300);
    CHECK(stillTracking());
    CHECK(!rig.sawSince(from, "PTZ 00", 50));
}

TEST_CASE(trackingLastsWithAutoConnectOn) {
    TrackRig rig;
    QAbstractButton* automatic = rig.window.findChild<QAbstractButton*>("autoConnect");
    CHECK(automatic != nullptr);
    automatic->setChecked(true);
    QTest::qWait(300);
    const std::size_t from = rig.track();
    for (int i = 0; i < 12; ++i) {  // qua vài nhịp hỏi trạng thái
        const std::size_t now = rig.received().size();
        QTest::qWait(500);
        CHECK(!rig.ratesSince(now).empty());
    }
    CHECK(rig.sawSince(from, "PA2"));
    CHECK(rig.state().contains("ĐANG BÁM") || rig.state().contains("đứng chờ"));
    automatic->setChecked(false);
}

TEST_CASE(anotherMotionCommandTakesOverWithoutBeingStopped) {
    TrackRig rig;
    rig.track();
    const std::size_t before = rig.received().size();
    rig.window.controller()->send("goto", [](topotek::Gimbal& g) { return g.goTo(10.0, 5.0); });
    CHECK(test::pumpUntil([&] { return rig.state().contains("nhường"); }));
    QTest::qWait(300);
    const auto all = rig.received();
    bool moved = false;
    for (std::size_t i = before; i < all.size(); ++i) {
        moved = moved || all[i].rfind("GIM ", 0) == 0;
        CHECK(all[i].rfind("PTZ 00", 0) != 0);
        CHECK(!moved || all[i].rfind("GSM ", 0) != 0);
    }
    CHECK(moved);
}

TEST_CASE(stopRightAfterTheTapCancels) {
    TrackRig rig;
    rig.control("trackTarget")->click();
    QTest::qWait(50);
    const std::size_t before = rig.settledCount();
    rig.tap(rig.target);
    rig.control("stopAll")->click();
    QTest::qWait(600);
    CHECK(rig.ratesSince(before).empty());
}

// Video vẫn chạy nhưng gimbal thôi trả góc: không biết camera đang nhìn đâu thì không được quay tiếp.
TEST_CASE(silentAngleReadsStopTheRotation) {
    topotek::fake::Options options;
    options.model.angleReplies = 3;
    TrackRig rig(options);
    const std::size_t from = rig.track();
    CHECK(test::pumpUntil([&] { return rig.state().contains("không đọc được góc"); }, 6000));
    QTest::qWait(300);
    CHECK(rig.standsStill(from));
}

TEST_CASE(refusedOrUnconnectedTapDoesNotMove) {
    TrackRig rig;
    rig.control("trackTarget")->click();
    rig.camera.stop();
    QImage flat(640, 360, QImage::Format_RGB32);
    flat.fill(Qt::gray);
    emit rig.window.video()->pipeline()->frameReady(flat);
    QTest::qWait(50);
    const std::size_t before = rig.settledCount();
    rig.tap(rig.target);
    CHECK(test::pumpUntil([&] { return rig.state().contains("trơn"); }));
    CHECK(rig.ratesSince(before).empty());
    rig.control("disconnect")->click();
    QTest::qWait(150);  // hàng kết nối hiện lại làm hình đổi cỡ
    rig.tap(rig.target);
    CHECK(rig.state().contains("chưa kết nối"));
}

TEST_CASE(lensValuesStayEqualInBothPanels) {
    TrackRig rig;
    const auto box = [&](const char* name) { return rig.window.findChild<QDoubleSpinBox*>(name); };
    box("trackZoom")->setValue(5);
    CHECK_EQ(box("touchZoom")->value(), 5.0);
    box("touchFov")->setValue(50);
    CHECK_EQ(box("trackFov")->value(), 50.0);
}

TEST_CASE(trackingAndTouchMoveAreMutuallyExclusive) {
    TrackRig rig;
    rig.control("touchMove")->click();
    rig.control("trackTarget")->click();
    CHECK(rig.control("trackTarget")->isChecked() && !rig.control("touchMove")->isChecked());
    rig.control("touchMove")->click();
    CHECK(rig.control("touchMove")->isChecked() && !rig.control("trackTarget")->isChecked());
}
