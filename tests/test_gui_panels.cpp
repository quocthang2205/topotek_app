// Mỗi lệnh trong bảng tab gọi được từ GUI: bấm nút và kiểm gói fake nhận được.
#include <QCheckBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTemporaryDir>

#include "gui_rig.h"
#include "test_support.h"

using test::GuiRig;

namespace {

struct Press {
    const char* tab;
    const char* button;
    const char* packet;  // "ID data" hoặc phần đầu của nó
};

const Press kPresses[] = {
    {"Gimbal", "Stop", "PTZ 00"},           {"Gimbal", "Home", "PTZ 05"},
    {"Gimbal", "Down 90", "PTZ 0A"},        {"Gimbal", "Lock", "PTZ 06"},
    {"Gimbal", "Follow", "PTZ 07"},         {"Gimbal", "Toggle", "PTZ 08"},
    {"Gimbal", "Motor on", "GMS 01"},       {"Gimbal", "Goto", "GIM 00001E00001E"},
    {"Gimbal", "Chỉ yaw", "GIY 00001E"},    {"Gimbal", "Chỉ pitch", "GIP 00001E"},
    {"Gimbal", "Đọc góc", "GAC 00"},        {"Lens", "Đọc zoompos", "ZOM 00"},
    {"Lens", "Đọc focuspos", "FOC 00"},     {"Lens", "Auto", "FCC 10"},
    {"Lens", "Manual", "FCC 11"},           {"Lens", "Gửi zfp", "ZFP NNNNNNNN"},
    {"Lens", "Đặt mag", "MUL 0010"},        {"Lens", "Đọc mag", "ZMP 00"},
    {"Lens", "Đặt dzoom", "DZM 00F010"},    {"Lens", "DZoom lên", "DZM 00A"},
    {"Lens", "DZoom xuống", "DZM 00B"},     {"Lens", "DZoom dừng", "DZM 00E"},
    {"Lens", "Đọc dzoom", "DZM 00"},        {"Image", "Đặt pip", "PIP 00"},
    {"Image", "PiP kế tiếp", "PIP 0A"},     {"Image", "Đặt palette", "IMG 00"},
    {"Image", "Palette kế tiếp", "IMG 0A"}, {"Image", "Day", "IRC 00"},
    {"Image", "Night", "IRC 01"},           {"Image", "Đặt fog", "DFG 000"},
    {"Image", "Rotate 0", "ROT 00"},        {"Image", "Rotate 180", "ROT 02"},
    {"Image", "Đặt res", "VID 00"},         {"Image", "Đặt codec", "ENT 00"},
    {"Image", "Đặt kbps", "BIT K04000"},    {"Image", "Đặt Mbps", "BIT 040000"},
    {"Image", "Đọc bitrate", "BIT 00"},     {"Capture", "Rec on", "REC 01"},
    {"Capture", "Rec off", "REC 00"},       {"Capture", "Rec toggle", "REC 0A"},
    {"Capture", "Cả hai", "CAP 01"},        {"Capture", "Ảnh thường", "CAP 02"},
    {"Capture", "Ảnh nhiệt", "CAP 03"},     {"Capture", "Kèm nhiệt độ", "CAP 05"},
    {"Capture", "Đọc sd", "SDC 00"},        {"Thermal / Laser", "Dải 1 (-20..150)", "TMR 00"},
    {"Thermal / Laser", "Dải 2 (-20..550)", "TMR 01"},
    {"Thermal / Laser", "Đo tpoint", "TMP 0000000000"},
    {"Thermal / Laser", "LRF single", "LRF 02"},
    {"Thermal / Laser", "LRF enable", "LRF 01"},
    {"Thermal / Laser", "LRF stop", "LRF 00"},
    {"Nav", "Gửi gps (nhị phân)", "GPS "},  {"Nav", "Gửi gpstext", "AZI "},
    {"Nav", "Gửi uav", "UAV "},             {"Nav", "synctime UTC", "UTC "},
    {"Nav", "synctime giờ máy (TIM)", "TIM "},
    {"Diagnostics", "info", "VSN 00"},      {"Diagnostics", "Chạy bench", "PTZ 05"},
};

QString messages(GuiRig& rig) {
    return rig.window.findChild<QPlainTextEdit*>("messages")->toPlainText();
}

}  // namespace

TEST_CASE(everyCommandButtonSendsItsPacket) {
    GuiRig rig;
    rig.connectGimbal();
    for (const auto& press : kPresses) {
        // Lệnh chờ cùng tên bị từ chối khi lệnh trước chưa xong.
        CHECK(test::pumpUntil([&] { return !rig.window.controller()->isBusy(); }, 8000));
        const std::size_t before = rig.received().size();
        GuiRig::click(rig.button(press.tab, press.button));
        if (!rig.sawSince(before, press.packet)) {
            test::fail(__FILE__, __LINE__, std::string(press.tab) + "/" + press.button + ": no " + press.packet);
        }
    }
}

TEST_CASE(watchReadRawAndTelemetry) {
    GuiRig rig;
    rig.connectGimbal();
    QCheckBox* watch = nullptr;
    for (QCheckBox* box : rig.window.findChildren<QCheckBox*>()) {
        watch = box->text() == "watch (luồng GIA/GAA)" ? box : watch;
    }
    CHECK(watch != nullptr);
    watch->click();
    CHECK(rig.sawSince(0, "GIA 01") && rig.sawSince(0, "GAA 01"));
    const auto live = [&] {
        for (QLabel* label : rig.window.findChildren<QLabel*>()) {
            if (label->text().startsWith("gyro: yaw")) {
                return true;
            }
        }
        return false;
    };
    CHECK(test::pumpUntil(live));

    auto* read = rig.button("Diagnostics", "Đọc ID");
    auto* send = rig.button("Diagnostics", "Gửi raw");
    for (QLineEdit* edit : read->parentWidget()->findChildren<QLineEdit*>()) {
        if (edit->maxLength() == 3) {
            edit->setText("ROT");
        } else if (edit->text().isEmpty()) {
            edit->setText("D2wMNU01");
        }
    }
    GuiRig::click(read);
    CHECK(rig.sawSince(0, "ROT 00"));
    CHECK(test::pumpUntil([&] { return messages(rig).contains("read: 00"); }));
    GuiRig::click(send);
    CHECK(rig.sawSince(0, "MNU 01"));
    // Đóng cửa sổ khi luồng góc đang bật phải tắt luồng.
    const std::size_t before = rig.received().size();
    rig.window.close();
    CHECK(rig.sawSince(before, "GIA 00") && rig.sawSince(before, "GAA 00"));
}

TEST_CASE(packetLogShowsAndAppendsToFile) {
    GuiRig rig;
    rig.connectGimbal();
    QTemporaryDir directory;
    const QString path = directory.filePath("packets.log");
    QPlainTextEdit* view = nullptr;
    for (QPlainTextEdit* candidate : rig.window.tabs()->findChildren<QPlainTextEdit*>()) {
        view = candidate;
    }
    CHECK(view != nullptr);
    for (QLineEdit* edit : rig.window.tabs()->findChildren<QLineEdit*>()) {
        if (edit->text() == "packets.log") {
            edit->setText(path);
        }
    }
    for (QCheckBox* box : rig.window.tabs()->findChildren<QCheckBox*>()) {
        if (box->text() == "hiện" || box->text() == "ghi nối vào file") {
            box->click();
        }
    }
    GuiRig::click(rig.button("Gimbal", "Home"));
    CHECK(test::pumpUntil([&] { return view->toPlainText().contains("Z -> #TPPG2wPTZ05"); }));
    CHECK(test::pumpUntil([&] { return view->toPlainText().contains("Z <- #"); }));
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    CHECK(file.readAll().contains("-> #TPPG2wPTZ05"));
}

TEST_CASE(invalidInputSendsNothingAndIsReported) {
    GuiRig rig;
    rig.connectGimbal();
    auto* goTo = rig.button("Gimbal", "Goto");
    for (QDoubleSpinBox* box : goTo->parentWidget()->findChildren<QDoubleSpinBox*>()) {
        box->setValue(box->maximum() > 300 ? 300 : box->value());  // ngoài Limits
    }
    GuiRig::click(goTo);
    QTest::qWait(200);
    CHECK(rig.received().empty());
    CHECK(messages(rig).contains("outside the configured limits"));
}

TEST_CASE(recOffPressedWhileRecOnWaitsIsAlwaysTheLastRecWrite) {
    topotek::fake::Options options;
    options.delay = std::chrono::milliseconds(250);  // giữ Rec on ở bước đọc thẻ để tạo đúng cuộc đua
    GuiRig rig(options);
    rig.connectGimbal();
    GuiRig::click(rig.button("Capture", "Rec on"));
    CHECK(rig.sawSince(0, "SDC 00"));
    GuiRig::click(rig.button("Capture", "Rec off"));
    CHECK(test::pumpUntil([&] { return !rig.window.controller()->isBusy(); }, 8000));
    std::vector<std::string> rec;
    for (const auto& packet : rig.received()) {
        if (packet.rfind("REC ", 0) == 0) rec.push_back(packet.substr(4));
    }
    CHECK(!rec.empty());
    CHECK_EQ(rec.back(), std::string("00"));
}
