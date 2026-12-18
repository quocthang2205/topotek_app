// Nút "Ghi stream": ghi luồng video đang xem ra file trên máy tính.
#pragma once

#include <QAbstractButton>

#include "gimbal-controller.h"
#include "video-pipeline.h"

// Chữ trên nút đổi thành thời gian và dung lượng trong lúc ghi.
void installStreamRecord(QAbstractButton* button, VideoPipeline* pipeline, GimbalController* controller);
