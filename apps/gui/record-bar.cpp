// Thanh trái: cài đặt ảnh, thẻ nhớ, chụp, bật/tắt quay.
#include <QLabel>

#include "bar-widgets.h"
#include "model-features.h"
#include "side-bars.h"

namespace {

// Kết quả gimbal trả về ngay dưới nút, để không phải mở log mới biết lệnh có được nhận.
void showResult(GimbalController* controller, QVBoxLayout* layout, const QString& job, const QString& name) {
    auto* label = new QLabel;
    label->setObjectName(name);
    label->setWordWrap(true);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet("font-size: 10px;");
    label->hide();
    layout->addWidget(label);
    QObject::connect(controller, &GimbalController::jobFinished, label,
                     [label, job](const QString& finished, const QString& result) {
                         if (finished == job) {
                             label->setText(result);
                             label->show();
                         }
                     });
    QObject::connect(controller, &GimbalController::connectedChanged, label, [label] { label->hide(); });
}

}  // namespace

QWidget* makeRecordBar(GimbalController* controller, QTabWidget* tabs, const OpenTab& openTab) {
    QVBoxLayout* layout = nullptr;
    QFrame* bar = makeBarFrame(layout);
    auto* settings = barButton(layout, "quickSettings", "Ảnh", theme::Glyph::Sliders, "Cài đặt ảnh và mã hóa");
    QObject::connect(settings, &QToolButton::clicked, bar, [openTab] { openTab("Image"); });

    auto* sd = barButton(layout, "quickSd", "Thẻ nhớ", theme::Glyph::SdCard);
    forwardTo(sd, tabButton(tabs, "Capture", "Đọc sd"));
    showResult(controller, layout, "sd", "sdResult");
    layout->addStretch(1);

    auto* snap = barButton(layout, "quickSnap", "Chụp", theme::Glyph::Snapshot, "Chụp ảnh thường");
    forwardTo(snap, tabButton(tabs, "Capture", "Ảnh thường"));
    auto* both = barButton(layout, "quickSnapBoth", "Chụp 2 ảnh", theme::Glyph::Snapshot, "Chụp cả ảnh thường và nhiệt");
    forwardTo(both, tabButton(tabs, "Capture", "Cả hai"));
    markFullModelOnly(both);
    showResult(controller, layout, "snap", "snapResult");
    layout->addStretch(1);

    // Hai nút riêng: phản hồi của gimbal không cho biết nó đang quay hay không, nên không đoán trạng thái.
    auto* start = barButton(layout, "quickRecOn", "Quay", theme::Glyph::RecordOn, "Bắt đầu quay (Rec on)");
    forwardTo(start, tabButton(tabs, "Capture", "Rec on"));
    auto* stop = barButton(layout, "quickRecOff", "Dừng quay", theme::Glyph::RecordOff, "Dừng quay (Rec off)");
    forwardTo(stop, tabButton(tabs, "Capture", "Rec off"));
    showResult(controller, layout, "rec", "recResult");
    return bar;
}
