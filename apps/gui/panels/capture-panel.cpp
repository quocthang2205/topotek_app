// Tab Capture: rec, snap, sd. Cả ba đều chờ gimbal phản hồi nên chạy trên luồng phụ.
#include "panel-base.h"
#include "model-features.h"
#include "panels.h"

namespace {

using topotek::Gimbal;

QString feedbackText(const std::optional<topotek::FileFeedback>& feedback, const QString& key) {
    if (!feedback) {
        return "không có phản hồi (đã cắm thẻ nhớ chưa?)";
    }
    return QString("%1=%2 file_id=%3").arg(key).arg(feedback->success ? "true" : "false").arg(feedback->fileId);
}

QString megabytes(const std::optional<int>& value) {
    return value ? QString::number(*value) + " MB" : QString("không rõ");
}

}  // namespace

QWidget* makeCapturePanel(GimbalController* controller) {
    auto* panel = new PanelBase(controller);
    using topotek::RecordAction;
    auto* record = panel->row("Ghi hình");
    const auto recordButton = [panel, record, controller](const QString& text, RecordAction action) {
        panel->button(record, text, [controller, action] {
            controller->runAsync("rec", [action](Gimbal& g) { return feedbackText(g.record(action), "recording"); });
        });
    };
    recordButton("Rec on", RecordAction::Start);
    recordButton("Rec off", RecordAction::Stop);
    recordButton("Rec toggle", RecordAction::Toggle);

    using topotek::SnapKind;
    auto* snap = panel->row("Chụp");
    const auto snapButton = [panel, snap, controller](const QString& text, SnapKind kind) {
        QPushButton* button = panel->button(snap, text, [controller, kind] {
            controller->runAsync("snap", [kind](Gimbal& g) { return feedbackText(g.snap(kind), "ok"); });
        });
        if (kind != SnapKind::Visible) {
            markFullModelOnly(button);
        }
    };
    snapButton("Cả hai", SnapKind::VisibleAndThermal);
    snapButton("Ảnh thường", SnapKind::Visible);
    snapButton("Ảnh nhiệt", SnapKind::Thermal);
    snapButton("Kèm nhiệt độ", SnapKind::WithTemperature);

    auto* sd = panel->row("Thẻ nhớ");
    panel->button(sd, "Đọc sd", [controller] {
        controller->runAsync("sd", [](Gimbal& g) {
            const auto info = g.sdInfo();
            return "còn " + megabytes(info.freeMb) + ", tổng " + megabytes(info.totalMb);
        });
    });
    panel->finish();
    return panel;
}
