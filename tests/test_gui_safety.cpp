// Không gửi gì trước khi bấm Kết nối, hộp xác nhận, và thoát gọn khi lệnh chờ đang chạy.
#include <QCheckBox>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QTimer>
#include <csignal>
#include <memory>

#include "gui_rig.h"
#include "signal-watcher.h"
#include "test_support.h"

using test::GuiRig;

namespace {

// Trả lời mọi hộp xác nhận hiện ra chừng nào timer trả về còn sống. `seen` cho biết hộp đã thật sự hiện.
std::unique_ptr<QTimer> answerDialog(bool* seen, const std::function<void(QMessageBox*)>& answer) {
    auto timer = std::make_unique<QTimer>();
    QTimer* raw = timer.get();
    QObject::connect(raw, &QTimer::timeout, raw, [raw, seen, answer] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            *seen = true;
            answer(box);
        }
    });
    timer->start(10);
    return timer;
}

struct Guarded {
    const char* tab;
    const char* button;
    const char* packet;
};
const Guarded kGuarded[] = {{"Gimbal", "Calibrate", "PTZ 09"},
                            {"Gimbal", "Motor off", "GMS 00"},
                            {"Thermal / Laser", "LRF liên tục", "LRF 03"}};

QString messages(GuiRig& rig) {
    return rig.window.findChild<QPlainTextEdit*>("messages")->toPlainText();
}

}  // namespace

TEST_CASE(defaultsTargetTheRealDeviceButAreEditable) {
    test::app();
    MainWindow window;  // chỉ đọc giá trị mặc định, không bấm gì
    CHECK_EQ(window.findChild<QLineEdit*>("ip")->text().toStdString(), std::string("192.168.144.108"));
    CHECK_EQ(window.findChild<QSpinBox*>("port")->value(), 9003);
    CHECK_EQ(window.findChild<QSpinBox*>("localPort")->value(), 9004);
    CHECK(!window.controller()->isConnected());
    CHECK(!window.video()->pipeline()->isRunning());
}

TEST_CASE(nothingIsSentBeforeConnect) {
    GuiRig rig;
    for (QPushButton* button : rig.window.tabs()->findChildren<QPushButton*>()) {
        rig.reveal(button);
        bool seen = false;
        const auto answering = answerDialog(&seen, [](QMessageBox* box) { box->button(QMessageBox::Yes)->click(); });
        button->click();
        QTest::mousePress(button, Qt::LeftButton);
        QTest::mouseRelease(button, Qt::LeftButton);
        QTest::qWait(15);
    }
    GuiRig::click(rig.window.findChild<QPushButton*>("stopAll"));
    QTest::qWait(300);
    CHECK(rig.received().empty());
    CHECK(messages(rig).contains("chưa kết nối"));

    rig.connectGimbal();  // mở socket và chạy timer telemetry cũng không được gửi gì
    QTest::qWait(400);
    CHECK(rig.received().empty());
}

TEST_CASE(cancellingConfirmationSendsNothing) {
    GuiRig rig;
    rig.connectGimbal();
    const std::vector<std::function<void(QMessageBox*)>> refusals = {
        [](QMessageBox* box) { box->button(QMessageBox::Cancel)->click(); },
        [](QMessageBox* box) { QTest::keyClick(box, Qt::Key_Escape); },
        [](QMessageBox* box) { QTest::keyClick(box, Qt::Key_Return); },  // nút mặc định là Cancel
    };
    for (const auto& guarded : kGuarded) {
        for (const auto& refuse : refusals) {
            bool seen = false;
            const auto answering = answerDialog(&seen, refuse);
            GuiRig::click(rig.button(guarded.tab, guarded.button));
            CHECK(seen);
        }
    }
    QTest::qWait(300);
    CHECK(rig.received().empty());

    for (const auto& guarded : kGuarded) {
        bool seen = false;
        const auto answering = answerDialog(&seen, [](QMessageBox* box) { box->button(QMessageBox::Yes)->click(); });
        const std::size_t before = rig.received().size();
        GuiRig::click(rig.button(guarded.tab, guarded.button));
        CHECK(seen && rig.sawSince(before, guarded.packet));
    }
}

// Như app thật: tín hiệu tới khi đang đứng trong hộp xác nhận, bên trong event loop chính.
TEST_CASE(terminationSignalWhileConfirmIsOpenSendsStopOnly) {
    GuiRig rig;
    CHECK(installShutdownOnSignals(rig.window));
    rig.connectGimbal();
    QPushButton* calibrate = rig.button("Gimbal", "Calibrate");
    bool seen = false;
    const auto signalling = answerDialog(&seen, [](QMessageBox*) { std::raise(SIGTERM); });
    QTimer::singleShot(0, calibrate, [calibrate] { calibrate->click(); });
    QTimer guard;  // không để test treo nếu tín hiệu không đóng được hộp thoại
    QObject::connect(&guard, &QTimer::timeout, qApp, &QCoreApplication::quit);
    guard.start(5000);
    QElapsedTimer timer;
    timer.start();
    qApp->exec();
    CHECK(seen && timer.elapsed() < 4000);
    CHECK(!rig.window.controller()->isConnected());
    CHECK(rig.sawSince(0, "PTZ 00"));
    for (const auto& packet : rig.received()) {
        CHECK(packet != "PTZ 09");
    }
}

TEST_CASE(closingWhileBlockingCallsRunIsQuickAndStops) {
    topotek::fake::Options silent;
    silent.dropEvery = 1;  // không trả lời gì: mọi lệnh chờ đều chờ hết hạn
    GuiRig rig(silent);
    rig.connectGimbal();
    GuiRig::click(rig.button("Diagnostics", "info"));
    GuiRig::click(rig.button("Diagnostics", "Chạy bench"));
    GuiRig::click(rig.button("Thermal / Laser", "Đọc temps"));
    GuiRig::click(rig.button("Thermal / Laser", "LRF single"));
    GuiRig::click(rig.button("Capture", "Rec on"));
    GuiRig::click(rig.button("Capture", "Đọc sd"));
    QTest::qWait(200);
    QElapsedTimer timer;
    timer.start();
    rig.window.close();
    CHECK(timer.elapsed() < 3000);
    CHECK(!rig.window.controller()->isConnected());
    CHECK(rig.sawSince(0, "PTZ 00"));
    QTest::qWait(200);  // kết quả muộn của luồng phụ không được làm sập ứng dụng
}

TEST_CASE(stopCancelsGotoWaitAndNoFurtherMotionFollows) {
    topotek::fake::Options frozen;
    frozen.model.frozen = true;
    GuiRig rig(frozen);
    rig.connectGimbal();
    auto* goTo = rig.button("Gimbal", "Goto");
    for (QCheckBox* box : rig.window.findChildren<QCheckBox*>()) {
        if (box->text() == "chờ và bù sai số") {
            box->setChecked(true);
        }
    }
    // Gimbal giả đứng yên ở 0,0 nên đích khác 0 không bao giờ tới.
    for (QDoubleSpinBox* box : goTo->parentWidget()->findChildren<QDoubleSpinBox*>()) {
        box->setValue(box->maximum() > 300 ? 20 : box->value());
    }
    GuiRig::click(goTo);
    CHECK(rig.sawSince(0, "GIM "));
    QTest::qWait(400);
    GuiRig::click(rig.window.findChild<QPushButton*>("stopAll"));
    CHECK(test::pumpUntil([&] { return messages(rig).contains("goto: bị hủy"); }));
    const std::size_t after = rig.received().size();
    QTest::qWait(800);
    for (std::size_t i = after; i < rig.received().size(); ++i) {
        CHECK(rig.received()[i].rfind("GIM ", 0) != 0);
    }
}
