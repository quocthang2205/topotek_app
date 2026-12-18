// Tab Capture: rec, snap, sd. Cả ba đều chờ gimbal phản hồi nên chạy trên luồng phụ.
#include <atomic>
#include <memory>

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

QString cardText(const topotek::SdInfo& sd) {
    if (!sd.cardPresent) {
        return {};
    }
    return *sd.cardPresent ? "thẻ TF: có" : "thẻ TF: không có";
}

// stops đếm số lần bấm dừng: lệnh quay còn chờ đọc thẻ không được chạy sau khi người dùng đã dừng.
QString recordResult(Gimbal& g, topotek::RecordAction action, const std::atomic<unsigned>& stops, unsigned seen) {
    QString card;
    const bool starts = action != topotek::RecordAction::Stop;
    if (starts) {
        const auto sd = g.sdInfo();
        card = cardText(sd);
        if (sd.cardPresent == false) {
            return card + "; gimbal báo không có thẻ TF, không gửi REC";
        }
        if (stops != seen) {
            return "đã hủy vì bấm dừng quay";
        }
    }
    const auto feedback = g.record(action);
    if (starts && stops != seen) {
        g.record(topotek::RecordAction::Stop);  // REC 01 có thể đã đi sau gói dừng của người dùng
        return "đã dừng lại vì bấm dừng quay";
    }
    if (feedback) {
        const QString state = feedback->success ? "quay: đang quay" : "quay: không quay";
        return (card.isEmpty() ? QString() : card + "; ") + state +
               QString("; file_id=%1").arg(feedback->fileId);
    }
    const auto state = g.recordingState();
    const QString stateText = !state ? "quay: không rõ"
                                     : (*state ? "quay: đang quay" : "quay: không quay");
    return (card.isEmpty() ? QString() : card + "; ") + stateText +
           "; không nhận được phản hồi file";
}

QString snapResult(Gimbal& g, topotek::SnapKind kind) {
    const auto sd = g.sdInfo();
    const QString card = cardText(sd);
    if (sd.cardPresent == false) {
        return card + "; gimbal báo không có thẻ TF, không gửi CAP";
    }
    const QString result = feedbackText(g.snap(kind), "ok");
    return card.isEmpty() ? result : card + "; " + result;
}

QString megabytes(const std::optional<int>& value) {
    return value ? QString::number(*value) + " MB" : QString("không rõ");
}

}  // namespace

QWidget* makeCapturePanel(GimbalController* controller) {
    auto* panel = new PanelBase(controller);
    using topotek::RecordAction;
    auto* record = panel->row("Ghi hình");
    auto stops = std::make_shared<std::atomic<unsigned>>(0);
    const auto recordButton = [panel, record, controller, stops](const QString& text, RecordAction action) {
        panel->button(record, text, [controller, action, stops] {
            // Tên riêng cho lệnh dừng: cùng tên thì bị từ chối khi lệnh quay còn đang chờ phản hồi.
            const bool stop = action == RecordAction::Stop;
            const unsigned seen = stop ? ++*stops : stops->load();
            controller->runAsync(stop ? "rec off" : "rec", [action, stops, seen](Gimbal& g) {
                return recordResult(g, action, *stops, seen);
            });
        });
    };
    recordButton("Rec on", RecordAction::Start);
    recordButton("Rec off", RecordAction::Stop);
    recordButton("Rec toggle", RecordAction::Toggle);

    using topotek::SnapKind;
    auto* snap = panel->row("Chụp");
    const auto snapButton = [panel, snap, controller](const QString& text, SnapKind kind) {
        QPushButton* button = panel->button(snap, text, [controller, kind] {
            controller->runAsync("snap", [kind](Gimbal& g) { return snapResult(g, kind); });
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
            if (info.cardPresent == false) {
                return QString("thẻ TF: không có; gimbal báo không có thẻ TF");
            }
            const QString capacity = "còn " + megabytes(info.freeMb) + ", tổng " + megabytes(info.totalMb);
            return info.cardPresent == true ? "thẻ TF: có; " + capacity : capacity;
        });
    });
    panel->finish();
    return panel;
}
