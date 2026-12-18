// Bộ bám ảnh: giữ đúng chỗ đã chạm, không trôi sang nền, vật khuất bao lâu cũng tìm lại.
#include <algorithm>
#include <cmath>
#include <random>

#include <QPainter>

#include "target-tracker.h"
#include "test_support.h"
#include "track_scene.h"

namespace {

using State = TargetTracker::State;

double distance(const QRectF& box, const QPointF& point) {
    return std::hypot(box.center().x() - point.x(), box.center().y() - point.y());
}

QImage variedScene(const QPointF& centre, double scale = 1.0, double cover = 0.0,
                   const QSize& size = {640, 360}, const QPointF& twin = {}) {
    static const QImage background = test::texture(1280, 720, 1, 40);
    static const QImage target = test::texture(128, 128, 2, 16);
    QImage image = background.scaled(size);
    QPainter painter(&image);
    const double side = size.width() / 10.0 * scale;
    const auto draw = [&](const QPointF& at) {
        const QPointF middle(at.x() * size.width(), at.y() * size.height());
        painter.drawImage(QRectF(middle - QPointF(side / 2, side / 2), QSizeF(side, side)), target);
    };
    draw(centre);
    if (!twin.isNull()) {
        draw(twin);
    }
    if (cover > 0) {
        const QPointF middle(centre.x() * size.width(), centre.y() * size.height());
        painter.fillRect(QRectF(middle.x() - side / 2, middle.y() - side / 2, side * cover, side), Qt::darkGreen);
    }
    return image;
}

}  // namespace

TEST_CASE(followsAMovingTargetAtBothStreamSizes) {
    for (const QSize& size : {QSize(1920, 1080), QSize(640, 360)}) {
        TargetTracker tracker;
        QPointF at(0.3, 0.4);
        CHECK_EQ(tracker.start(test::scene(at, false, size), at, 0.1).toStdString(), std::string());
        for (int i = 1; i <= 90; ++i) {
            at += QPointF(0.005, 0.002);
            const auto result = tracker.update(test::scene(at, false, size));
            CHECK(result.state == State::Tracking);
            CHECK(distance(result.box, at) < 0.02);
        }
    }
}

TEST_CASE(refusesWhatCannotBeTracked) {
    TargetTracker tracker;
    CHECK(!tracker.start({}, {0.5, 0.5}, 0.1).isEmpty());
    QImage flat(1280, 720, QImage::Format_RGB32);
    flat.fill(Qt::gray);
    CHECK(!tracker.start(flat, {0.5, 0.5}, 0.1).isEmpty());
    CHECK(!tracker.start(test::scene({0.5, 0.5}), {1.2, 0.5}, 0.1).isEmpty());
    CHECK(tracker.update(test::scene({0.5, 0.5})).state == State::Lost);  // chưa chọn được vật nào
}

TEST_CASE(shortOcclusionResumesOnTheSameTarget) {
    TargetTracker tracker;
    const QPointF at(0.4, 0.5);
    CHECK(tracker.start(test::scene(at), at, 0.1).isEmpty());
    for (int i = 0; i < 10; ++i) {
        CHECK(tracker.update(test::scene(at)).state == State::Tracking);
    }
    for (int i = 0; i < 30; ++i) {
        CHECK(tracker.update(test::scene(at, true)).state == State::Hidden);
    }
    const QPointF moved(0.43, 0.5);  // vật nhích đi trong lúc khuất
    const auto result = tracker.update(test::scene(moved));
    CHECK(result.state == State::Tracking);
    CHECK(distance(result.box, moved) < 0.02);
}

TEST_CASE(longOcclusionIsNeverGivenUp) {
    TargetTracker tracker;
    const QPointF at(0.4, 0.5);
    CHECK(tracker.start(test::scene(at), at, 0.1).isEmpty());
    for (int i = 0; i < 300; ++i) {
        CHECK(tracker.update(test::scene(at, true)).state == State::Hidden);
    }
    const QPointF elsewhere(0.75, 0.3);  // ngoài vùng quanh chỗ cũ: phải tìm cả hình mới thấy
    TargetTracker::Result result;
    for (int i = 0; i < 5; ++i) {
        result = tracker.update(test::scene(elsewhere));
    }
    CHECK(result.state == State::Tracking);
    CHECK(distance(result.box, elsewhere) < 0.02);
}

TEST_CASE(targetLeavingThePictureDoesNotPullTheBoxOntoTheBackground) {
    TargetTracker tracker;
    QPointF at(0.7, 0.5);
    CHECK(tracker.start(test::scene(at), at, 0.1).isEmpty());
    for (; at.x() < 1.1; at.rx() += 0.005) {
        const auto result = tracker.update(test::scene(at));
        CHECK(result.state == State::Hidden || distance(result.box, at) < 0.02);
    }
    for (int i = 0; i < 60; ++i) {
        CHECK(tracker.update(test::scene(at)).state == State::Hidden);
    }
    for (; at.x() > 0.7; at.rx() -= 0.005) {
        tracker.update(test::scene(at));
    }
    const auto result = tracker.update(test::scene(at));
    CHECK(result.state == State::Tracking);
    CHECK(distance(result.box, at) < 0.02);
}

// Rung nhẹ, nhiễu và đổi sáng liên tục là thứ làm khung trôi dần nếu mẫu so sánh bị học đè.
TEST_CASE(boxStaysOnTheTappedSpot) {
    TargetTracker tracker;
    const QPointF start(0.45, 0.5);
    CHECK(tracker.start(test::scene(start, false, {640, 360}), start, 0.1).isEmpty());
    for (int i = 1; i <= 600; ++i) {
        const QPointF at = start + QPointF(0.05 * std::sin(i * 0.05), 0.03 * std::sin(i * 0.031));
        QImage image = test::scene(at, false, {640, 360});
        QPainter painter(&image);
        painter.fillRect(image.rect(), QColor(0, 0, 0, 40 + static_cast<int>(40 * std::sin(i * 0.01))));
        painter.end();
        const auto result = tracker.update(image);
        CHECK(result.state == State::Tracking);
        CHECK(distance(result.box, at) < 0.015);
    }
}

TEST_CASE(identicalObjectDoesNotStealTheLockWhileTheTappedOneIsHidden) {
    TargetTracker tracker;
    const QPointF tapped(0.28, 0.5), twin(0.75, 0.5);
    CHECK(tracker.start(variedScene(tapped, 1.0, 0.0, {640, 360}, twin), tapped, 0.1).isEmpty());
    for (int i = 0; i < 12; ++i) {
        CHECK(tracker.update(variedScene(tapped, 1.0, 0.0, {640, 360}, twin)).state == State::Tracking);
    }
    TargetTracker::Result result;
    for (int i = 0; i < 12; ++i) {
        result = tracker.update(variedScene(tapped, 1.0, 1.0, {640, 360}, twin));
    }
    CHECK(result.state == State::Hidden);
    CHECK(distance(result.box, tapped) < 0.02);
}

TEST_CASE(followsSlowGrowthWithoutLettingTheBoxRunAway) {
    TargetTracker tracker;
    const QPointF at(0.48, 0.5);
    CHECK(tracker.start(variedScene(at), at, 0.1).isEmpty());
    for (int i = 1; i <= 80; ++i) {
        const double scale = 1.0 + 0.5 * i / 80.0;
        const auto result = tracker.update(variedScene(at, scale));
        CHECK(result.state == State::Tracking);
        CHECK(distance(result.box, at) < 0.015);
        CHECK(result.box.width() > 0.075 && result.box.width() < 0.18);
    }
}

TEST_CASE(tracksAtEveryEdgeAndCornerWithoutThrowing) {
    const std::vector<QPointF> places{{0.06, 0.11}, {0.5, 0.11}, {0.94, 0.11}, {0.06, 0.5},
                                      {0.94, 0.5},  {0.06, 0.89}, {0.5, 0.89},  {0.94, 0.89}};
    for (const QPointF& at : places) {
        TargetTracker tracker;
        CHECK(tracker.start(test::scene(at, false, {640, 360}), at, 0.1).isEmpty());
        for (int i = 0; i < 8; ++i) {
            const auto result = tracker.update(test::scene(at, false, {640, 360}));
            CHECK(result.state == State::Tracking);
            CHECK(distance(result.box, at) < 0.02);
        }
    }
}

TEST_CASE(frameSizeCanChangeDuringTracking) {
    TargetTracker tracker;
    QPointF at(0.35, 0.45);
    CHECK(tracker.start(test::scene(at, false, {1920, 1080}), at, 0.1).isEmpty());
    for (int i = 0; i < 12; ++i) {
        at += QPointF(0.004, 0.001);
        CHECK(distance(tracker.update(test::scene(at, false, {1920, 1080})).box, at) < 0.02);
    }
    for (int i = 0; i < 20; ++i) {
        at += QPointF(0.004, 0.001);
        const auto result = tracker.update(test::scene(at, false, {640, 360}));
        CHECK(result.state == State::Tracking);
        CHECK(distance(result.box, at) < 0.02);
    }
}

TEST_CASE(moderateNoiseAndBlurDoNotMoveTheLock) {
    TargetTracker tracker;
    const QPointF at(0.55, 0.48);
    CHECK(tracker.start(test::scene(at, false, {640, 360}), at, 0.1).isEmpty());
    std::mt19937 random(7);
    for (int i = 0; i < 30; ++i) {
        QImage image = test::scene(at, false, {640, 360});
        QPainter painter(&image);
        for (int n = 0; n < 350; ++n) {
            painter.fillRect(static_cast<int>(random() % 640), static_cast<int>(random() % 360), 2, 2,
                             QColor(255, 255, 255, 70));
        }
        painter.end();
        image = image.scaled(320, 180, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                    .scaled(640, 360, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const auto result = tracker.update(image);
        CHECK(result.state == State::Tracking);
        CHECK(distance(result.box, at) < 0.02);
    }
}

TEST_CASE(slowCoverFromOneSidePausesWithoutDraggingTheBox) {
    TargetTracker tracker;
    const QPointF at(0.42, 0.52);
    CHECK(tracker.start(variedScene(at), at, 0.1).isEmpty());
    for (int i = 1; i <= 12; ++i) {
        const auto result = tracker.update(variedScene(at, 1.0, i / 12.0));
        CHECK(result.state == State::Hidden || distance(result.box, at) < 0.02);
    }
    for (int i = 0; i < 6; ++i) {
        const auto result = tracker.update(variedScene(at, 1.0, 1.0));
        CHECK(result.state == State::Hidden);
        CHECK(distance(result.box, at) < 0.02);
    }
}

// Chữ camera in đè: trắng viền đen, đứng yên trong khi cảnh trượt qua. Khung phải đi theo cảnh.
TEST_CASE(cameraTextDoesNotHoldTheBox) {
    for (const QSize& size : {QSize(320, 180), QSize(1280, 720), QSize(1920, 1072)}) {
        const auto shot = [&](const QPointF& at) {
            QImage image = test::scene(at, false, size);
            QPainter painter(&image);
            const double unit = size.width() / 480.0;  // một điểm của font OSD
            std::mt19937 glyph(5);
            for (int column = 0; column < 46; ++column) {
                for (int line = 0; line < 10; ++line) {
                    if (glyph() % 2) {
                        const double left = (7 + column) * unit;
                        const double top = 0.308 * size.height() + line * unit;
                        painter.fillRect(QRectF(left - unit, top, unit, unit), Qt::black);
                        painter.fillRect(QRectF(left, top, unit, unit), QColor(236, 236, 236));
                    }
                }
            }
            return image;
        };
        TargetTracker tracker;
        QPointF at(0.08, 0.33);
        CHECK(tracker.start(shot(at), at, 0.1).isEmpty());
        for (int i = 0; i < 60; ++i) {
            at += QPointF(0.005, 0.001);
            const auto result = tracker.update(shot(at));
            CHECK(result.state == State::Tracking);
            CHECK(distance(result.box, at) < 0.03);
        }
    }
}

TEST_CASE(osdEraseDoesNotRemoveARealBlackObjectAgainstAWhiteWall) {
    const auto shot = [](double x) {
        QImage image(640, 360, QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter painter(&image);
        painter.fillRect(QRectF((x - 0.05) * image.width(), 0.30 * image.height(), 0.1 * image.width(),
                                0.05 * image.height()),
                         Qt::black);
        return image;
    };
    TargetTracker tracker;
    // Vật thật có biên trắng-đen trong hàng chữ không được coi là chữ OSD rồi xóa đi.
    CHECK(tracker.start(shot(0.1), {0.1, 0.325}, 0.08).isEmpty());
    const auto result = tracker.update(shot(0.13));
    CHECK(result.state == State::Tracking);
    CHECK(distance(result.box, {0.13, 0.325}) < 0.02);
}
