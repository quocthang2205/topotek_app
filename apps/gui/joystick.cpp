#include "joystick.h"

#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>
#include <QtMath>
#include <algorithm>

#include "theme.h"

namespace {

constexpr int kThrottleMs = 50;
constexpr double kPadOfOuter = 0.82;    // vùng điều khiển nằm trong vòng tốc độ
constexpr double kSectorInner = 0.5;    // nhấn ngoài mức này là bấm cung mũi tên
constexpr double kKnobTravel = 0.75;    // núm đi tối đa tới đây
constexpr double kKnobRadius = 0.24;
constexpr double kDeadZone = 0.08;      // tay rung quanh tâm không được làm gimbal nhúc nhích
constexpr double kRingStartDeg = 225;   // dưới bên trái, quét 270 độ theo chiều kim đồng hồ
constexpr double kRingSpanDeg = 270;

double outerRadius(const QWidget& widget) {
    return std::min(widget.width(), widget.height()) / 2.0 - 8;
}

}  // namespace

Joystick::Joystick(QWidget* parent) : HoldButton(QString(), parent) {
    setObjectName("joystick");
    setMinimumSize(sizeHint());
    throttle_.setSingleShot(true);
    throttle_.setInterval(kThrottleMs);
    connect(&throttle_, &QTimer::timeout, this, &Joystick::flush);
    // Nối trước mọi nơi dùng: hủy lệnh đang chờ rồi lệnh dừng mới được gửi đi.
    connect(this, &HoldButton::holdStopped, this, &Joystick::reset);
}

void Joystick::setSpeed(int speed) {
    speed = std::clamp(speed, kMinSpeed, kMaxSpeed);
    if (speed != speed_) {
        speed_ = speed;
        emit speedChanged(speed_);
        update();
    }
}

double Joystick::padRadius() const {
    return outerRadius(*this) * kPadOfOuter;
}

QPoint Joystick::padPoint(double x, double y) const {
    return (centre() + QPointF(x, -y) * padRadius()).toPoint();
}

QPoint Joystick::ringPoint(double fraction) const {
    const double angle = qDegreesToRadians(kRingStartDeg - kRingSpanDeg * fraction);
    return (centre() + QPointF(std::cos(angle), -std::sin(angle)) * outerRadius(*this)).toPoint();
}

void Joystick::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }
    const QPointF offset = QPointF(event->pos()) - centre();
    const double distance = std::hypot(offset.x(), offset.y()) / padRadius();
    if (distance > 1.0) {
        if (distance <= 1.0 / kPadOfOuter + 0.1) {  // vòng tốc độ: chỉnh, không quay gimbal
            adjustingSpeed_ = true;
            dragRing(event->pos());
        }
        return;
    }
    const bool onKnob = distance <= kKnobRadius * 1.3;
    if (!onKnob && distance <= kSectorInner) {
        return;
    }
    setFocus(Qt::MouseFocusReason);  // có focus thì mới phát hiện được mất focus
    dragging_ = onKnob;
    startHold();
    if (!onKnob) {  // cung mũi tên: chạy hết tốc độ theo một trục
        const bool horizontal = std::abs(offset.x()) > std::abs(offset.y());
        const QPointF direction = horizontal ? QPointF(offset.x() > 0 ? 1 : -1, 0)
                                             : QPointF(0, offset.y() < 0 ? 1 : -1);
        knob_ = direction;
        request(direction);
    }
}

// Khác nút giữ thường: kéo ra ngoài vẫn đang giữ, núm chỉ bị chặn ở mép.
void Joystick::mouseMoveEvent(QMouseEvent* event) {
    if (adjustingSpeed_) {
        dragRing(event->pos());
    } else if (dragging_ && isHeld()) {  // sau STOP chuột còn đè cũng không được chạy lại
        dragKnob(event->pos());
    }
    event->accept();
}

void Joystick::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        adjustingSpeed_ = false;
        releaseHold();
    }
    event->accept();
}

// Bàn phím không cho biết hướng nên không được bắt đầu giữ.
void Joystick::keyPressEvent(QKeyEvent* event) {
    QWidget::keyPressEvent(event);
}

void Joystick::keyReleaseEvent(QKeyEvent* event) {
    QWidget::keyReleaseEvent(event);
}

void Joystick::dragKnob(const QPointF& position) {
    const QPointF offset = position - centre();
    QPointF deflection = QPointF(offset.x(), -offset.y()) / (padRadius() * kKnobTravel);
    const double length = std::hypot(deflection.x(), deflection.y());
    if (length > 1.0) {
        deflection /= length;
    }
    knob_ = deflection;
    request(length < kDeadZone ? QPointF() : deflection);
    update();
}

void Joystick::dragRing(const QPointF& position) {
    const QPointF offset = position - centre();
    const double degrees = qRadiansToDegrees(std::atan2(-offset.y(), offset.x()));
    double fraction = std::fmod(kRingStartDeg - degrees + 360.0, 360.0) / kRingSpanDeg;
    if (fraction > 1.0) {  // khe hở phía dưới: lấy đầu gần hơn
        fraction = fraction > (360.0 / kRingSpanDeg + 1.0) / 2 ? 0.0 : 1.0;
    }
    setSpeed(kMinSpeed + qRound(fraction * (kMaxSpeed - kMinSpeed)));
}

void Joystick::request(const QPointF& deflection) {
    wanted_ = QPoint(qRound(deflection.x() * speed_), qRound(deflection.y() * speed_));
    if (wanted_.isNull()) {
        throttle_.stop();  // về giữa thì dừng ngay, không chờ
    }
    if (!throttle_.isActive()) {
        flush();
    }
}

void Joystick::flush() {
    if (!isHeld() || wanted_ == sent_) {
        return;
    }
    sent_ = wanted_;
    throttle_.start();
    emit moved(sent_.x(), sent_.y());
}

void Joystick::reset() {
    throttle_.stop();
    dragging_ = false;
    knob_ = wanted_ = sent_ = {};
    update();
}

void Joystick::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const double outer = outerRadius(*this);
    const double pad = padRadius();
    const auto circle = [this](double radius) {
        return QRectF(centre() - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius));
    };

    // Bốn cung mũi tên; cung đang giữ đổi sang màu nhấn.
    for (int sector = 0; sector < 4; ++sector) {  // phải, trên, trái, dưới
        const QPointF axis(sector == 0 ? 1 : sector == 2 ? -1 : 0, sector == 1 ? 1 : sector == 3 ? -1 : 0);
        const bool active = isHeld() && !dragging_ && knob_ == axis;
        painter.setPen(QPen(QColor(theme::kBackground), 2));
        painter.setBrush(QColor(active ? theme::kAccent : "#2E3032"));
        painter.drawPie(circle(pad), (sector * 90 - 45) * 16, 90 * 16);
        const QPointF tip = centre() + QPointF(axis.x(), -axis.y()) * pad * 0.86;
        const QPointF back = centre() + QPointF(axis.x(), -axis.y()) * pad * 0.73;
        const QPointF side = QPointF(axis.y(), axis.x()) * pad * 0.1;
        painter.setPen(QPen(QColor(theme::kText), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPolyline(QPolygonF({back + side, tip, back - side}));
    }
    QRadialGradient shade(centre() - QPointF(pad, pad) * 0.25, pad);
    shade.setColorAt(0, QColor("#262628"));
    shade.setColorAt(1, QColor("#37393B"));
    painter.setPen(QPen(QColor("#37393B"), 2));
    painter.setBrush(shade);
    painter.drawEllipse(circle(pad * kSectorInner));

    const double fraction = double(speed_ - kMinSpeed) / (kMaxSpeed - kMinSpeed);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(theme::kDivider), 8, Qt::SolidLine, Qt::RoundCap));
    painter.drawArc(circle(outer), qRound(kRingStartDeg * 16), qRound(-kRingSpanDeg * 16));
    painter.setPen(QPen(QColor(theme::kAccent), 8, Qt::SolidLine, Qt::RoundCap));
    painter.drawArc(circle(outer), qRound(kRingStartDeg * 16), qRound(-kRingSpanDeg * fraction * 16));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(theme::kText));
    painter.drawEllipse(QPointF(ringPoint(fraction)), 7, 7);

    const QPointF knob = centre() + QPointF(knob_.x(), -knob_.y()) * pad * kKnobTravel;
    const double size = pad * kKnobRadius;
    painter.drawEllipse(knob, size, size);
    QFont number = font();
    number.setBold(true);
    number.setPixelSize(qRound(size * 0.9));
    painter.setFont(number);
    painter.setPen(QColor(theme::kCard));
    painter.drawText(QRectF(knob - QPointF(size, size), QSizeF(2 * size, 2 * size)), Qt::AlignCenter,
                     QString::number(speed_));
}
