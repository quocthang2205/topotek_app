// Thanh kết nối: chọn UDP hoặc serial, nút Kết nối, Ngắt và STOP.
#pragma once

#include <QLineEdit>
#include <QWidget>

#include "gimbal-controller.h"

// `ip` nhận ô IP: video RTSP vẫn đi qua mạng kể cả khi điều khiển bằng serial.
QWidget* makeConnectionBar(GimbalController* controller, QLineEdit*& ip);
