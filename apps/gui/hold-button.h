// Nút "giữ để chuyển động". Mọi cách mất tay giữ (nhả, rời nút, mất focus, cửa sổ mất kích hoạt,
// ẩn, khóa nút) đều phát holdStopped, vì gimbal/ống kính chạy tới khi nhận lệnh dừng.
#pragma once

#include <QPushButton>

class HoldButton : public QPushButton {
    Q_OBJECT

public:
    explicit HoldButton(const QString& text, QWidget* parent = nullptr);
    bool isHeld() const { return held_; }
    void releaseHold();  // không làm gì nếu đang không giữ

signals:
    void holdStarted();
    void holdStopped();

protected:
    bool event(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void startHold();

private:

    bool held_ = false;
};
