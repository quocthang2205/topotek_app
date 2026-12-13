// Bảng phủ trên video.
#pragma once

#include "panels/panel-base.h"
#include "theme.h"

// Nuốt chuột để bấm vào khoảng trống của bảng không bị hiểu là chọn điểm đo nhiệt.
inline PanelBase* makeOverlay(GimbalController* controller, const QString& name, const QString& title) {
    auto* overlay = new PanelBase(controller);
    overlay->setObjectName(name);
    overlay->setAttribute(Qt::WA_NoMousePropagation);
    overlay->setAttribute(Qt::WA_StyledBackground);
    overlay->setStyleSheet(QString("#%1 { background: %2; border-radius: 10px; }").arg(name, theme::kCard));
    overlay->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Maximum);
    overlay->text("<b>" + title + "</b>");
    overlay->hide();
    return overlay;
}
