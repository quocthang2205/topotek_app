// Chế độ "Bám mục tiêu": bật lên rồi chạm vào vật, app bám vật trong video và gửi
// tốc độ quay cho gimbal. Không dùng lệnh bám của gimbal: KHY10S90 nhận LOC/TRC nhưng không bám.
#pragma once

#include <QAbstractButton>
#include <QCheckBox>

#include "panels/panel-base.h"
#include "video-widget.h"

// Trả bảng phủ, hiện khi toggle bật. Tắt toggle là dừng bám.
PanelBase* makeTrackTarget(GimbalController* controller, VideoWidget* video, QAbstractButton* toggle,
                           const QCheckBox* invertYaw, const QCheckBox* invertPitch);
