// Thanh quay chụp bên trái, thanh gimbal bên phải, cùng bảng bật ra và bàn điều khiển phủ trên video.
#pragma once

#include <QTabWidget>
#include <functional>

#include "gimbal-controller.h"

using OpenTab = std::function<void(const QString&)>;

struct ControlBar {
    QWidget* bar;
    QList<QWidget*> overlays;  // đặt đè lên video, ẩn cho tới khi bấm nút tương ứng
    QWidget* pad;              // một phần tử của overlays
};

QWidget* makeRecordBar(GimbalController* controller, QTabWidget* tabs, const OpenTab& openTab);
ControlBar makeControlBar(GimbalController* controller, QTabWidget* tabs, const OpenTab& openTab);
