// "Chạm để xoay": chạm một điểm trên hình, gimbal xoay để điểm đó về giữa.
#pragma once

#include <QAbstractButton>
#include <QCheckBox>

#include "panels/panel-base.h"
#include "video-widget.h"

// Trả về bảng chỉnh của chế độ (chỉ hiện khi toggle bật). Hai ô đảo chiều dùng chung với joystick.
PanelBase* makeTouchMove(GimbalController* controller, VideoWidget* video, QAbstractButton* toggle,
                         const QCheckBox* invertYaw, const QCheckBox* invertPitch);
