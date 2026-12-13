// "Tự kết nối": mở liên kết và video khi bật, rồi hỏi gimbal định kỳ để biết nó còn trả lời.
#pragma once

#include <QAbstractButton>
#include <QTimer>
#include <functional>

#include "gimbal-controller.h"

// Chỉ gửi gói đọc. Trả về timer để cửa sổ dừng nó khi đóng.
QTimer* installAutoConnect(QAbstractButton* toggle, GimbalController* controller, QAbstractButton* connectButton,
                           std::function<void()> startVideo);
