// Joystick: dấu và tỉ lệ tốc độ, nhả là dừng, không gửi gì khi không cần, không gửi dồn.
#include <QCheckBox>
#include <QMouseEvent>

#include "gui_rig.h"
#include "joystick.h"
#include "test_support.h"

using test::GuiRig;

namespace {

struct Stick {
    GuiRig rig;
    Joystick* stick = nullptr;

    Stick() {
        rig.connectGimbal();
        rig.window.findChild<QAbstractButton*>("quickPad")->click();
        stick = rig.window.findChild<Joystick*>("joystick");
        stick->setSpeed(20);
    }
    void press(const QPoint& at) { QTest::mousePress(stick, Qt::LeftButton, Qt::NoModifier, at); }
    void release(const QPoint& at) { QTest::mouseRelease(stick, Qt::LeftButton, Qt::NoModifier, at); }
    void drag(const QPoint& to) {  // QTest::mouseMove không mang theo nút đang đè
        QMouseEvent move(QEvent::MouseMove, QPointF(to), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(stick, &move);
    }
    // Byte GSM: yaw rồi pitch, mỗi số là hex bù hai.
    bool sends(std::size_t from, int yaw, int pitch) {
        char data[5];
        std::snprintf(data, sizeof data, "%02X%02X", yaw & 0xFF, pitch & 0xFF);
        return rig.sawSince(from, std::string("GSM ") + data);
    }
    int countSince(std::size_t from, const std::string& id) {
        int count = 0;
        const auto all = rig.received();
        for (std::size_t i = from; i < all.size(); ++i) {
            count += all[i].rfind(id, 0) == 0;
        }
        return count;
    }
};

}  // namespace

TEST_CASE(knobSpeedFollowsDeflectionAndReleaseStops) {
    Stick s;
    std::size_t before = s.rig.settledCount();
    s.press(s.stick->padPoint(0, 0));
    s.drag(s.stick->padPoint(0.375, 0));  // nửa hành trình núm sang phải
    CHECK(s.sends(before, 10, 0));
    before = s.rig.settledCount();
    s.drag(s.stick->padPoint(0, 0.75));  // hết hành trình lên trên: pitch âm theo mặc định
    CHECK(s.sends(before, 0, -20));
    before = s.rig.settledCount();
    s.release(s.stick->padPoint(0, 0.75));
    CHECK(s.rig.sawSince(before, "PTZ 00"));
    CHECK(!s.stick->isHeld());
    CHECK(s.stick->knobOffset().isNull());
}

TEST_CASE(invertBoxesFlipTheSigns) {
    Stick s;
    s.rig.window.findChild<QCheckBox*>("invertYaw")->setChecked(true);
    s.rig.window.findChild<QCheckBox*>("invertPitch")->setChecked(true);
    const std::size_t before = s.rig.settledCount();
    s.press(s.stick->padPoint(0, 0));
    s.drag(s.stick->padPoint(0.75, 0));
    CHECK(s.sends(before, -20, 0));
    s.release(s.stick->padPoint(0.75, 0));
    const std::size_t next = s.rig.settledCount();
    s.press(s.stick->padPoint(0, 0.75));  // cung mũi tên phía trên
    CHECK(s.sends(next, 0, 20));
    s.release(s.stick->padPoint(0, 0.75));
}

TEST_CASE(draggingOutsideClampsAndKeepsHolding) {
    Stick s;
    const std::size_t before = s.rig.settledCount();
    s.press(s.stick->padPoint(0, 0));
    s.drag(QPoint(s.stick->width() + 500, s.stick->height() / 2));
    CHECK(s.sends(before, 20, 0));
    CHECK(s.stick->isHeld());
    s.release(QPoint(s.stick->width() + 500, s.stick->height() / 2));
    CHECK(s.rig.sawSince(before, "PTZ 00"));
}

TEST_CASE(centrePressSendsNoRate) {
    Stick s;
    const std::size_t before = s.rig.settledCount();
    s.press(s.stick->padPoint(0, 0));
    s.drag(s.stick->padPoint(0.02, 0.02));  // tay rung trong vùng chết
    QTest::qWait(150);
    CHECK_EQ(s.countSince(before, "GSM"), 0);
    s.release(s.stick->padPoint(0.02, 0.02));
}

TEST_CASE(speedRingSendsNothing) {
    Stick s;
    const std::size_t before = s.rig.settledCount();
    s.press(s.stick->ringPoint(0.0));
    CHECK_EQ(s.stick->speed(), Joystick::kMinSpeed);
    s.drag(s.stick->ringPoint(1.0));
    CHECK_EQ(s.stick->speed(), Joystick::kMaxSpeed);
    CHECK(!s.stick->isHeld());
    s.release(s.stick->ringPoint(1.0));
    QTest::qWait(150);
    CHECK_EQ(s.rig.received().size(), before);
}

TEST_CASE(burstOfMovesIsThrottledAndNothingFollowsStop) {
    Stick s;
    const std::size_t before = s.rig.settledCount();
    s.press(s.stick->padPoint(0, 0));
    for (int i = 1; i <= 50; ++i) {
        s.drag(s.stick->padPoint(0.75 * i / 50, 0));
    }
    s.release(s.stick->padPoint(0.75, 0));  // còn một tốc độ đang chờ gửi
    CHECK(s.rig.sawSince(before, "PTZ 00"));
    const std::size_t stopped = s.rig.settledCount();
    QTest::qWait(150);
    CHECK(s.countSince(before, "GSM") <= 2);
    CHECK_EQ(s.rig.received().size(), stopped);
}

TEST_CASE(stopButtonEndsTheDragForGood) {
    Stick s;
    std::size_t before = s.rig.settledCount();
    s.press(s.stick->padPoint(0, 0));
    s.drag(s.stick->padPoint(0.75, 0));
    CHECK(s.sends(before, 20, 0));
    GuiRig::click(s.rig.window.findChild<QPushButton*>("stopAll"));
    CHECK(!s.stick->isHeld());
    before = s.rig.settledCount();
    s.drag(s.stick->padPoint(0, 0.75));  // chuột vẫn đè
    QTest::qWait(150);
    CHECK_EQ(s.countSince(before, "GSM"), 0);
}
