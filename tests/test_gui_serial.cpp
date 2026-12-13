// GUI qua serial: MainWindow thật, gimbal giả trên pseudo-terminal. Không bao giờ mở cổng serial thật.
#include <QComboBox>
#include <QPlainTextEdit>

#include "gui_rig.h"
#include "pty_rig.h"
#include "test_support.h"

using test::GuiRig;
using test::SerialFake;

namespace {

void chooseSerial(MainWindow& window, const std::string& device) {
    window.findChild<QComboBox*>("transport")->setCurrentText("Serial");
    window.findChild<QLineEdit*>("serialDevice")->setText(QString::fromStdString(device));
}

}  // namespace

TEST_CASE(serialIsNeverPreselected) {
    test::app();
    MainWindow window;
    CHECK_EQ(window.findChild<QComboBox*>("transport")->currentText().toStdString(), std::string("UDP"));
    auto* device = window.findChild<QLineEdit*>("serialDevice");
    CHECK(device->text().isEmpty() && !device->isEnabled());
    window.findChild<QComboBox*>("transport")->setCurrentText("Serial");
    CHECK(device->isEnabled());
    CHECK(!window.findChild<QSpinBox*>("port")->isEnabled());
    CHECK(window.findChild<QLineEdit*>("ip")->isEnabled());  // video vẫn cần IP
    GuiRig::click(window.findChild<QPushButton*>("connect"));
    CHECK(!window.controller()->isConnected());
    CHECK(window.findChild<QPlainTextEdit*>("messages")->toPlainText().contains("chưa nhập cổng serial"));
}

TEST_CASE(connectSendsNothingThenCommandsUseSourceU) {
    test::app();
    SerialFake fake;
    MainWindow window;
    chooseSerial(window, fake.path());
    window.show();
    GuiRig::click(window.findChild<QPushButton*>("connect"));
    CHECK(window.controller()->isConnected());
    QTest::qWait(100);
    CHECK(fake.received().empty());
    GuiRig::click(window.findChild<QPushButton*>("stopAll"));
    CHECK(test::pumpUntil([&] { return fake.count('U', "PTZ", "00") >= 3; }));
    GuiRig::click(window.findChild<QPushButton*>("disconnect"));
    CHECK(test::pumpUntil([&] { return fake.count('U', "PTZ", "00") >= 6; }));
    CHECK(!window.controller()->isConnected());
}
