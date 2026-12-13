// Cần joystick: núm kéo thả, bốn cung mũi tên và vòng chỉnh tốc độ.
// Kế thừa HoldButton để mọi cách mất tay giữ (mất focus, bị ẩn, ngắt kết nối, STOP) đều phát holdStopped.
#pragma once

#include <QTimer>

#include "hold-button.h"

class Joystick : public HoldButton {
    Q_OBJECT

public:
    static constexpr int kMinSpeed = 1;
    static constexpr int kMaxSpeed = 99;

    explicit Joystick(QWidget* parent = nullptr);

    int speed() const { return speed_; }
    void setSpeed(int speed);
    // Vị trí trên widget, tính theo tỉ lệ bán kính vùng điều khiển; x sang phải, y lên trên.
    QPoint padPoint(double x, double y) const;
    QPoint ringPoint(double fraction) const;  // điểm trên vòng tốc độ, 0 là chậm nhất
    QPointF knobOffset() const { return knob_; }
    QSize sizeHint() const override { return QSize(230, 230); }

signals:
    // Tốc độ theo màn hình (phải và lên là dương), chỉ phát khi đang giữ. (0, 0) là núm đã về giữa.
    void moved(int right, int up);
    void speedChanged(int speed);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    double padRadius() const;
    QPointF centre() const { return QPointF(width() / 2.0, height() / 2.0); }
    void dragKnob(const QPointF& position);
    void dragRing(const QPointF& position);
    void request(const QPointF& deflection);
    void flush();
    void reset();

    int speed_ = 10;  // thấp vì đơn vị tốc độ của gimbal chưa đo
    QPointF knob_;    // độ lệch của núm, chiều dài tối đa 1, y lên trên
    QPoint wanted_;
    QPoint sent_;
    QTimer throttle_;  // chuột phát hàng trăm sự kiện mỗi giây, không gửi từng cái xuống gimbal
    bool dragging_ = false;
    bool adjustingSpeed_ = false;
};
