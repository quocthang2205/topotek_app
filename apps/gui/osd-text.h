// Xóa chữ camera in đè lên hình (khoảng cách laser, zoom, giờ quay, thẻ nhớ). Chữ đứng yên trên màn hình và rất nét,
// nên bộ bám dễ dính vào nó thay vì vật, khi đó gimbal quay mãi mà vật không về giữa.
#pragma once

#include <opencv2/core.hpp>

// frame: khung gốc BGRA. small: bản thu nhỏ BGR của nó, được sửa tại chỗ.
void eraseOsdText(const cv::Mat& frame, cv::Mat& small);
