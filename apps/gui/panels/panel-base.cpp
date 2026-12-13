#include "panel-base.h"

#include <QMessageBox>
#include <thread>

namespace {

// Echo của lệnh ghi trùng ID với câu đọc: chờ nó đi qua để không đọc nhầm echo.
constexpr std::chrono::milliseconds kEchoSettle{200};

void addLabelled(QHBoxLayout* row, const QString& label, QWidget* widget) {
    if (!label.isEmpty()) {
        row->addWidget(new QLabel(label));
    }
    row->addWidget(widget);
}

}  // namespace

PanelBase::PanelBase(GimbalController* controller) : controller_(controller), layout_(new QVBoxLayout(this)) {}

QHBoxLayout* PanelBase::row(const QString& title) {
    auto* result = new QHBoxLayout;
    if (!title.isEmpty()) {
        auto* label = new QLabel(title);
        label->setMinimumWidth(80);
        result->addWidget(label);
    }
    layout_->addLayout(result);
    return result;
}

QPushButton* PanelBase::button(QHBoxLayout* row, const QString& text, const std::function<void()>& clicked,
                               const QString& tip) {
    auto* result = new QPushButton(text);
    result->setToolTip(tip);
    result->setAutoDefault(false);
    connect(result, &QPushButton::clicked, controller_, clicked);
    row->addWidget(result);
    return result;
}

QPushButton* PanelBase::command(QHBoxLayout* row, const QString& text, const GimbalController::Action& action,
                                const QString& tip) {
    GimbalController* controller = controller_;
    return button(row, text, [controller, text, action] { controller->send(text, action); }, tip);
}

HoldButton* PanelBase::holdButton(QHBoxLayout* row, const QString& text, const std::function<void()>& start,
                                  const std::function<void()>& stop, const QString& tip) {
    auto* result = new HoldButton(text);
    result->setToolTip(tip);
    connect(result, &HoldButton::holdStarted, controller_, start);
    connect(result, &HoldButton::holdStopped, controller_, stop);
    connect(controller_, &GimbalController::releaseHoldsRequested, result, &HoldButton::releaseHold);
    row->addWidget(result);
    return result;
}

QSpinBox* PanelBase::spin(QHBoxLayout* row, const QString& label, int low, int high, int value) {
    auto* result = new QSpinBox;
    result->setRange(low, high);
    result->setValue(value);
    addLabelled(row, label, result);
    return result;
}

QDoubleSpinBox* PanelBase::real(QHBoxLayout* row, const QString& label, double low, double high, double value,
                                int decimals) {
    auto* result = new QDoubleSpinBox;
    result->setDecimals(decimals);  // đặt trước setRange để biên không bị làm tròn
    result->setRange(low, high);
    result->setValue(value);
    addLabelled(row, label, result);
    return result;
}

QComboBox* PanelBase::combo(QHBoxLayout* row, const QString& label, const QStringList& items) {
    auto* result = new QComboBox;
    result->addItems(items);
    addLabelled(row, label, result);
    return result;
}

QLineEdit* PanelBase::edit(QHBoxLayout* row, const QString& label, const QString& text) {
    auto* result = new QLineEdit(text);
    addLabelled(row, label, result);
    return result;
}

QLabel* PanelBase::text(const QString& content) {
    auto* result = new QLabel(content);
    result->setWordWrap(true);
    result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout_->addWidget(result);
    return result;
}

void PanelBase::finish() {
    layout_->addStretch(1);
}

bool PanelBase::confirm(const QString& title, const QString& question) {
    QMessageBox box(QMessageBox::Warning, title, question, QMessageBox::Yes | QMessageBox::Cancel, this);
    box.setDefaultButton(QMessageBox::Cancel);
    box.setEscapeButton(QMessageBox::Cancel);
    return box.exec() == QMessageBox::Yes;
}

void PanelBase::writeThenRead(const QString& name, const GimbalController::Action& write, char dst,
                              const char* id) {
    if (!controller_->send(name, write)) {
        return;
    }
    controller_->runAsync(name + " đọc lại", [dst, id](topotek::Gimbal& gimbal) {
        std::this_thread::sleep_for(kEchoSettle);
        const auto reply = gimbal.read(dst, id);
        return reply ? QString::fromStdString(*reply) : QString("không có phản hồi");
    });
}
