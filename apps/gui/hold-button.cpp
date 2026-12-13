#include "hold-button.h"

#include <QKeyEvent>
#include <QMouseEvent>

namespace {

bool isHoldKey(const QKeyEvent* event) {
    return event->key() == Qt::Key_Space || event->key() == Qt::Key_Select;
}

}  // namespace

HoldButton::HoldButton(const QString& text, QWidget* parent) : QPushButton(text, parent) {
    setFocusPolicy(Qt::StrongFocus);  // có focus thì mới phát hiện được mất focus
    setAutoDefault(false);
}

void HoldButton::startHold() {
    if (held_) {
        return;
    }
    held_ = true;
    setDown(true);
    emit holdStarted();
}

void HoldButton::releaseHold() {
    if (!held_) {
        return;
    }
    held_ = false;
    setDown(false);
    emit holdStopped();
}

bool HoldButton::event(QEvent* event) {
    const bool lost = event->type() == QEvent::WindowDeactivate || event->type() == QEvent::UngrabMouse ||
                      (event->type() == QEvent::EnabledChange && !isEnabled());
    if (lost) {
        releaseHold();
    }
    return QPushButton::event(event);
}

void HoldButton::mousePressEvent(QMouseEvent* event) {
    QPushButton::mousePressEvent(event);
    if (event->button() == Qt::LeftButton && isDown()) {
        startHold();
    }
}

void HoldButton::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        releaseHold();
    }
    QPushButton::mouseReleaseEvent(event);
}

// Không gọi lớp cha: QPushButton sẽ tự nhấn lại khi chuột quay về, sau khi đã gửi dừng.
void HoldButton::mouseMoveEvent(QMouseEvent* event) {
    if (!rect().contains(event->pos())) {
        releaseHold();
    }
    event->accept();
}

void HoldButton::keyPressEvent(QKeyEvent* event) {
    if (!isHoldKey(event)) {
        QPushButton::keyPressEvent(event);
    } else if (!event->isAutoRepeat()) {
        startHold();
    }
}

void HoldButton::keyReleaseEvent(QKeyEvent* event) {
    if (!isHoldKey(event)) {
        QPushButton::keyReleaseEvent(event);
    } else if (!event->isAutoRepeat()) {
        releaseHold();
    }
}

void HoldButton::focusOutEvent(QFocusEvent* event) {
    releaseHold();
    QPushButton::focusOutEvent(event);
}

void HoldButton::hideEvent(QHideEvent* event) {
    releaseHold();
    QPushButton::hideEvent(event);
}
