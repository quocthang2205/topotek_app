#include "camera-overlays.h"

#include <string>

#include "model-features.h"
#include "overlay.h"

namespace {

using topotek::FocusAction;
using topotek::Gimbal;

const char* const kByManual = "Theo tài liệu hãng 2020, chưa thử trên máy này. Gimbal không trả giá trị hiện tại "
                              "nên không đọc lại và không khôi phục được giá trị cũ.";

// Gửi nguyên văn "địa chỉ, độ dài, w, ID, dữ liệu"; thư viện thêm đầu gói và CRC.
void sendFrame(GimbalController* controller, const QString& name, const std::string& frame) {
    controller->send(name, [frame](Gimbal& g) { return g.raw(frame); });
}

// Một dòng "chọn rồi đặt". Camera một ống kính chỉ dùng chữ số thứ hai, chữ số đầu để 0.
QHBoxLayout* setting(PanelBase* panel, const QString& title, const char* id, const QStringList& choices, int current,
             int firstValue) {
    auto* row = panel->row(title);
    auto* box = panel->combo(row, {}, choices);
    box->setCurrentIndex(current);
    box->setObjectName(QString("camera") + id);
    GimbalController* controller = panel->controller();
    QPushButton* apply = panel->button(row, "Đặt", [controller, box, id, title, firstValue] {
        const char value = "0123456789AB"[firstValue + box->currentIndex()];
        sendFrame(controller, title + " " + box->currentText(), std::string("D2w") + id + "0" + value);
    }, kByManual);
    apply->setObjectName(QString("apply") + id);
    return row;
}

}  // namespace

PanelBase* makeFocusOverlay(GimbalController* controller) {
    PanelBase* overlay = makeOverlay(controller, "focusOverlay", "Focus");
    const auto stop = [controller] {
        controller->send("focus dừng", [](Gimbal& g) { return g.focus(FocusAction::Stop); });
    };
    auto* moves = overlay->row();
    for (const auto& [text, action] : {std::pair{"Focus +", FocusAction::Near},
                                       std::pair{"Focus -", FocusAction::Far}}) {
        const QString name = text;
        const FocusAction move = action;
        overlay->holdButton(moves, name, [controller, name, move] {
            controller->send(name, [move](Gimbal& g) { return g.focus(move); });
        }, stop, "Giữ để lấy nét, nhả là dừng.");
    }
    auto* modes = overlay->row();
    overlay->command(modes, "Tự động", [](Gimbal& g) { return g.focus(FocusAction::Auto); });
    overlay->command(modes, "Chỉnh tay", [](Gimbal& g) { return g.focus(FocusAction::Manual); });
    auto* read = overlay->row();
    overlay->button(read, "Đọc vị trí", [controller] {
        controller->runAsync("vị trí focus", [](Gimbal& g) {
            const auto position = g.focusPosition();
            return position ? QString::number(*position) : QString("không có phản hồi");
        });
    });
    auto* value = overlay->text("vị trí: chưa đọc");
    value->setObjectName("focusValue");
    QObject::connect(controller, &GimbalController::jobFinished, value,
                     [value](const QString& job, const QString& result) {
                         if (job == "vị trí focus") {
                             value->setText("vị trí: " + result);
                         }
                     });
    return overlay;
}

PanelBase* makeCameraOverlay(GimbalController* controller) {
    PanelBase* overlay = makeOverlay(controller, "cameraOverlay", "Camera");
    auto* light = overlay->row("Ngày/đêm");
    overlay->command(light, "Ngày (màu)", [](Gimbal& g) { return g.day(); });
    overlay->command(light, "Đêm (đen trắng)", [](Gimbal& g) { return g.night(); });

    // Đo trên KHY10S90: gimbal chỉ dội lại cân bằng trắng, bù sáng và menu, hình không đổi.
    markFullModelOnly(setting(overlay, "Cân bằng trắng", "AWB",
            {"Tự động", "Ban đêm", "Đèn sợi đốt", "Huỳnh quang", "Huỳnh quang ấm", "Ban ngày", "Nhiều mây",
             "Chạng vạng", "Bóng râm"}, 0, 0));
    markFullModelOnly(setting(overlay, "Bù sáng EV", "EVS", {"-3", "-2", "-1", "0", "+1", "+2", "+3"}, 3, 0));
    auto* iso = overlay->row("ISO");
    auto* isoLevel = overlay->combo(iso, {}, {"Tự động", "100", "200", "400", "800", "1600"});
    isoLevel->setObjectName("cameraISO");
    auto* applyIso = overlay->button(iso, "Đặt", [controller, isoLevel] {
        const int level = isoLevel->currentIndex();
        controller->send("ISO " + isoLevel->currentText(), [level](Gimbal& g) { return g.iso(level); });
    }, "Theo PDF hãng năm 2020, chưa thử trên máy này. Máy này không trả giá trị ISO hiện tại.");
    applyIso->setObjectName("applyISO");
    setting(overlay, "Ảnh chụp", "PIC", {"4 MP", "8 MP", "13 MP", "16 MP"}, 0, 0);
    setting(overlay, "Video", "VID", {"720p", "1080p"}, 1, 0);

    markFullModelOnly(overlay->text("Menu OSD của camera (hiện trên hình)"));
    const auto key = [overlay, controller](QHBoxLayout* row, const QString& text, char code) {
        overlay->button(row, text, [controller, text, code] {
            sendFrame(controller, "menu " + text, std::string("D2wMNU0") + code);
        }, kByManual);
    };
    auto* top = overlay->row();
    key(top, "Menu", '6');
    key(top, "Lên", '1');
    key(top, "OK", '5');
    auto* bottom = overlay->row();
    key(bottom, "Trái", '3');
    key(bottom, "Xuống", '2');
    key(bottom, "Phải", '4');
    markFullModelOnly(top);
    markFullModelOnly(bottom);
    return overlay;
}
