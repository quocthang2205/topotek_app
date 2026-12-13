// Khung chung của các tab: xếp hàng widget, tạo nút, hỏi xác nhận, ghi rồi đọc lại.
#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QVBoxLayout>
#include <functional>

#include "gimbal-controller.h"
#include "hold-button.h"

class PanelBase : public QWidget {
public:
    explicit PanelBase(GimbalController* controller);
    GimbalController* controller() const { return controller_; }

    QHBoxLayout* row(const QString& title = {});  // hàng mới, các widget sau được thêm vào đó
    QPushButton* button(QHBoxLayout* row, const QString& text, const std::function<void()>& clicked,
                        const QString& tip = {});
    // Nút bấm là gửi luôn một lệnh ghi.
    QPushButton* command(QHBoxLayout* row, const QString& text, const GimbalController::Action& action,
                         const QString& tip = {});
    // start chạy khi bắt đầu giữ, stop khi mất tay giữ vì bất kỳ lý do gì.
    HoldButton* holdButton(QHBoxLayout* row, const QString& text, const std::function<void()>& start,
                           const std::function<void()>& stop, const QString& tip = {});
    QSpinBox* spin(QHBoxLayout* row, const QString& label, int low, int high, int value);
    QDoubleSpinBox* real(QHBoxLayout* row, const QString& label, double low, double high, double value,
                         int decimals = 2);
    QComboBox* combo(QHBoxLayout* row, const QString& label, const QStringList& items);
    QLineEdit* edit(QHBoxLayout* row, const QString& label, const QString& text = {});
    QLabel* text(const QString& content = {});  // nhãn chiếm cả hàng
    void finish();                              // đẩy nội dung lên đầu tab

    bool confirm(const QString& title, const QString& question);  // mặc định là Cancel
    // Gửi lệnh ghi rồi đọc lại ID trên luồng phụ để người dùng tự đối chiếu.
    void writeThenRead(const QString& name, const GimbalController::Action& write, char dst, const char* id);

private:
    GimbalController* controller_;
    QVBoxLayout* layout_;
};
