// Thanh trạng thái trên cùng: tên app, trạng thái điều khiển và video, hai nút mở ngăn, nút STOP.
#pragma once

#include <QToolButton>

#include "gimbal-controller.h"
#include "video-widget.h"

struct TopBar {
    QWidget* widget;
    QToolButton* connectionToggle;  // hiện/ẩn hàng kết nối
    QToolButton* advancedToggle;    // hiện/ẩn ngăn các tab đầy đủ
    QToolButton* autoConnect;       // tự mở liên kết và video
};

TopBar makeTopBar(GimbalController* controller, VideoWidget* video);
