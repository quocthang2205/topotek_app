// Thanh trái: cài đặt ảnh, thẻ nhớ, chụp, bật/tắt quay.
#include <QLabel>

#include "bar-widgets.h"
#include "model-features.h"
#include "side-bars.h"

namespace {

// Kết quả gimbal trả về ngay dưới nút, để không phải mở log mới biết lệnh có được nhận.
void showResult(GimbalController* controller, QVBoxLayout* layout, const QStringList& jobs, const QString& name) {
    auto* label = new QLabel;
    label->setObjectName(name);
    label->setWordWrap(true);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet("font-size: 10px;");
    label->hide();
    layout->addWidget(label);
    QObject::connect(controller, &GimbalController::jobFinished, label,
                     [label, jobs](const QString& finished, const QString& result) {
                         if (jobs.contains(finished)) {
                             label->setText(result);
                             label->show();
                         }
                     });
    QObject::connect(controller, &GimbalController::connectedChanged, label, [label] { label->hide(); });
}

QLabel* stateLabel(QVBoxLayout* layout, const QString& name, const QString& text) {
    auto* label = new QLabel(text);
    label->setObjectName(name);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet("font-size: 10px;");
    layout->addWidget(label);
    return label;
}

}  // namespace

QWidget* makeRecordBar(GimbalController* controller, QTabWidget* tabs, const OpenTab& openTab) {
    QVBoxLayout* layout = nullptr;
    QFrame* bar = makeBarFrame(layout);
    auto* settings = barButton(layout, "quickSettings", "Ảnh", theme::Glyph::Sliders, "Cài đặt ảnh và mã hóa");
    QObject::connect(settings, &QToolButton::clicked, bar, [openTab] { openTab("Image"); });

    auto* sd = barButton(layout, "quickSd", "Thẻ nhớ", theme::Glyph::SdCard);
    forwardTo(sd, tabButton(tabs, "Capture", "Đọc sd"));
    auto* cardState = stateLabel(layout, "quickCardState", "Thẻ TF: chưa biết");
    showResult(controller, layout, {"sd"}, "sdResult");
    layout->addStretch(1);

    auto* snap = barButton(layout, "quickSnap", "Chụp", theme::Glyph::Snapshot, "Chụp ảnh thường");
    forwardTo(snap, tabButton(tabs, "Capture", "Ảnh thường"));
    auto* both = barButton(layout, "quickSnapBoth", "Chụp 2 ảnh", theme::Glyph::Snapshot, "Chụp cả ảnh thường và nhiệt");
    forwardTo(both, tabButton(tabs, "Capture", "Cả hai"));
    markFullModelOnly(both);
    showResult(controller, layout, {"snap"}, "snapResult");
    layout->addStretch(1);

    // Hai nút riêng để lệnh dừng luôn có thể gửi, kể cả khi trạng thái trước đó chưa biết.
    auto* start = barButton(layout, "quickRecOn", "Quay", theme::Glyph::RecordOn, "Bắt đầu quay (Rec on)");
    forwardTo(start, tabButton(tabs, "Capture", "Rec on"));
    auto* stop = barButton(layout, "quickRecOff", "Dừng quay", theme::Glyph::RecordOff, "Dừng quay (Rec off)");
    forwardTo(stop, tabButton(tabs, "Capture", "Rec off"));
    auto* recordState = stateLabel(layout, "quickRecordState", "Quay: chưa biết");
    showResult(controller, layout, {"rec", "rec off"}, "recResult");
    QObject::connect(controller, &GimbalController::jobFinished, bar,
                     [cardState, recordState](const QString& job, const QString& result) {
                         if ((job == "sd" || job == "rec" || job == "snap") && result.contains("thẻ TF: có")) {
                             cardState->setText("Thẻ TF: có");
                         }
                         if ((job == "sd" || job == "rec" || job == "snap") && result.contains("thẻ TF: không có")) {
                             cardState->setText("Thẻ TF: không có");
                         }
                         const bool rec = job == "rec" || job == "rec off";
                         if (rec && result.contains("quay: đang quay")) {
                             recordState->setText("Quay: đang quay");
                         } else if (rec && result.contains("quay: không quay")) {
                             recordState->setText("Quay: không quay");
                         } else if (rec && result.contains("quay: không rõ")) {
                             recordState->setText("Quay: chưa biết");
                         }
                     });
    QObject::connect(controller, &GimbalController::connectedChanged, bar,
                     [cardState, recordState] {
                         cardState->setText("Thẻ TF: chưa biết");
                         recordState->setText("Quay: chưa biết");
                     });
    return bar;
}
