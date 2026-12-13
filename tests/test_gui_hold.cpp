// Mọi nút giữ-để-chuyển-động đều gửi dừng khi mất tay giữ, theo mọi cách.
#include <csignal>
#include <functional>

#include "gui_rig.h"
#include "joystick.h"
#include "signal-watcher.h"
#include "test_support.h"

using test::GuiRig;

namespace {

// Trong tab: rate 4, zoom 2, focus 2, aperture 2, dzoom 2. Phủ trên video: zoom 2, focus 2, joystick 1, đẩy hướng 4.
constexpr int kHoldButtons = 21;

struct Expected {
    std::string start;
    std::string stop;
};

// Suy lệnh dừng phải thấy từ gói bắt đầu mà fake nhận được.
Expected expectedFor(const std::string& start) {
    const std::string id = start.substr(0, 3);
    if (id == "GSM") {
        return {start, "PTZ 00"};
    }
    if (id == "DZM") {
        return {start, "DZM " + start.substr(4, 1) + "0E"};
    }
    return {start, id + " 00"};
}

QList<HoldButton*> holdButtons(GuiRig& rig) {
    return rig.window.findChildren<HoldButton*>();
}

using Release = std::function<void(GuiRig&, HoldButton*)>;

// Nhấn giữ, chờ gói bắt đầu, làm mất tay giữ, rồi đòi gói dừng tương ứng.
void holdThenLose(GuiRig& rig, HoldButton* button, const Release& release, const char* how) {
    rig.reveal(button);
    button->setFocus(Qt::MouseFocusReason);
    const std::size_t before = rig.settledCount();
    const auto* stick = qobject_cast<Joystick*>(button);
    QTest::mousePress(button, Qt::LeftButton, Qt::NoModifier, stick ? stick->padPoint(0.8, 0) : QPoint());
    const bool started = test::pumpUntil([&] { return rig.received().size() > before; });
    CHECK(started && button->isHeld());
    if (!started) {
        return;
    }
    const Expected expected = expectedFor(rig.received()[before]);
    CHECK(expected.start != expected.stop);
    release(rig, button);
    if (!rig.sawSince(before + 1, expected.stop)) {
        test::fail(__FILE__, __LINE__, std::string(how) + ": no " + expected.stop + " after " + expected.start);
    }
    CHECK(!button->isHeld());
}

void forEveryButton(const Release& release, const char* how) {
    GuiRig rig;
    rig.connectGimbal();
    const auto buttons = holdButtons(rig);
    CHECK_EQ(buttons.size(), kHoldButtons);
    for (HoldButton* button : buttons) {
        if (!rig.window.isVisible()) {
            rig.show();
        }
        if (!rig.window.controller()->isConnected()) {
            rig.connectGimbal();
        }
        holdThenLose(rig, button, release, how);
    }
}

}  // namespace

TEST_CASE(stopsOnMouseRelease) {
    forEveryButton([](GuiRig&, HoldButton* b) { QTest::mouseRelease(b, Qt::LeftButton); }, "mouse release");
}

TEST_CASE(stopsOnFocusLoss) {
    forEveryButton([](GuiRig&, HoldButton* b) { b->clearFocus(); }, "focus loss");
}

TEST_CASE(stopsOnWindowDeactivation) {
    QWidget* other = nullptr;
    test::app();
    QWidget window;
    other = &window;
    forEveryButton([other](GuiRig& rig, HoldButton*) {
        other->show();
        other->activateWindow();
        CHECK(QTest::qWaitForWindowActive(other));
        other->hide();
        rig.window.activateWindow();
    }, "window deactivation");
}

TEST_CASE(stopsWhenTabIsSwitched) {
    // Nút trong tab mất vì đổi tab, nút phủ trên video mất vì đóng bảng.
    forEveryButton([](GuiRig& rig, HoldButton* held) {
        for (const auto& [name, toggle] : {std::pair{"zoomOverlay", "quickZoom"}, std::pair{"focusOverlay", "quickFocus"},
                                           std::pair{"gimbalOverlay", "quickGimbal"},
                                           std::pair{"padOverlay", "quickPad"}}) {
            if (rig.window.findChild<QWidget*>(name)->isAncestorOf(held)) {
                rig.window.findChild<QAbstractButton*>(toggle)->click();
                return;
            }
        }
        rig.window.tabs()->setCurrentIndex((rig.window.tabs()->currentIndex() + 1) % rig.window.tabs()->count());
    }, "tab switch or overlay close");
}

TEST_CASE(stopsOnDisconnect) {
    forEveryButton([](GuiRig& rig, HoldButton*) {
        GuiRig::click(rig.window.findChild<QPushButton*>("disconnect"));
    }, "disconnect");
}

TEST_CASE(stopsOnWindowClose) {
    forEveryButton([](GuiRig& rig, HoldButton*) {
        rig.window.close();
        CHECK(!rig.window.controller()->isConnected());
    }, "close");
}

TEST_CASE(stopsOnGlobalStopButton) {
    forEveryButton([](GuiRig& rig, HoldButton*) {
        GuiRig::click(rig.window.findChild<QPushButton*>("stopAll"));
    }, "STOP");
}

// Gửi thẳng từng sự kiện vào nút: mất focus không được che mất đường xử lý này.
TEST_CASE(stopsOnDeactivateUngrabAndDisableByThemselves) {
    forEveryButton([](GuiRig&, HoldButton* b) {
        QEvent deactivate(QEvent::WindowDeactivate);
        QApplication::sendEvent(b, &deactivate);
    }, "WindowDeactivate event");
    forEveryButton([](GuiRig&, HoldButton* b) {
        QEvent ungrab(QEvent::UngrabMouse);
        QApplication::sendEvent(b, &ungrab);
    }, "UngrabMouse event");
    forEveryButton([](GuiRig&, HoldButton* b) {
        b->setEnabled(false);
        b->setEnabled(true);
    }, "disable");
}

TEST_CASE(keyboardHoldAndDragOutside) {
    GuiRig rig;
    rig.connectGimbal();
    auto* button = static_cast<HoldButton*>(rig.button("Lens", "Zoom in"));
    button->setFocus();
    std::size_t before = rig.settledCount();
    QTest::keyPress(button, Qt::Key_Space);
    CHECK(rig.sawSince(before, "ZMC 02"));
    QTest::keyRelease(button, Qt::Key_Space);
    CHECK(rig.sawSince(before, "ZMC 00"));

    before = rig.settledCount();
    QTest::mousePress(button, Qt::LeftButton);
    CHECK(rig.sawSince(before, "ZMC 02"));
    QMouseEvent leave(QEvent::MouseMove, QPointF(-50, -50), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(button, &leave);
    CHECK(rig.sawSince(before, "ZMC 00"));
    // Chuột quay lại khi vẫn đang đè: không được tự chạy lại.
    const std::size_t after = rig.settledCount();
    QMouseEvent back(QEvent::MouseMove, QPointF(3, 3), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(button, &back);
    QTest::qWait(150);
    for (std::size_t i = after; i < rig.received().size(); ++i) {
        CHECK(rig.received()[i] != "ZMC 02");
    }
}

TEST_CASE(terminationSignalsSendStopAndDisconnect) {
    GuiRig rig;
    CHECK(installShutdownOnSignals(rig.window));
    for (const int number : {SIGINT, SIGTERM}) {
        if (!rig.window.isVisible()) {
            rig.show();
        }
        rig.connectGimbal();
        auto* button = static_cast<HoldButton*>(rig.button("Gimbal", "Yaw +"));
        holdThenLose(rig, button, [number](GuiRig&, HoldButton*) { std::raise(number); }, "signal");
        CHECK(test::pumpUntil([&] { return !rig.window.controller()->isConnected(); }));
    }
}
