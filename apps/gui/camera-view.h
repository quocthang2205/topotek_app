// Đổi khoảng cách trên hình ra góc quay. Dùng chung cho chạm để xoay và bám mục tiêu.
#pragma once

#include <cmath>

// Trang bán KHY10S90 ghi góc nhìn ngang 61,5° (±5 %) ở 1x. Quay thử 3° trên máy thật thì hình dịch khớp với số này.
constexpr double kDefaultFovDeg = 61.5;
constexpr double kDegPerRad = 180.0 / 3.14159265358979323846;

// Nửa bề rộng hình ứng với tan(nửa góc nhìn); zoom chia nhỏ góc nhìn đi.
inline double viewSlope(double offset, double fovDeg, double zoom) {
    return offset * 2.0 * std::tan(fovDeg / 2.0 / kDegPerRad) / zoom;
}

// offset: khoảng cách tới giữa hình, đơn vị là bề rộng hình. Trả độ, cùng dấu với offset.
inline double viewAngle(double offset, double fovDeg, double zoom) {
    return std::atan(viewSlope(offset, fovDeg, zoom)) * kDegPerRad;
}

struct Turn {
    double yaw = 0;
    double pitch = 0;
};

// Yaw và pitch phải quay thêm bao nhiêu độ để điểm (x sang phải, y xuống dưới) về giữa hình.
// pitchDeg: pitch hiện tại, nhìn xuống là dương. Cần nó vì yaw quay quanh trục đứng: camera càng chúi thì cùng một góc
// yaw làm hình dịch càng ít, và quá 90° thì hình dịch ngược chiều.
inline Turn turnTo(double x, double y, double fovDeg, double zoom, double pitchDeg) {
    const double right = viewSlope(x, fovDeg, zoom);
    const double down = viewSlope(y, fovDeg, zoom);
    const double pitch = pitchDeg / kDegPerRad;
    const double ahead = std::cos(pitch) - down * std::sin(pitch);
    const double below = std::sin(pitch) + down * std::cos(pitch);
    const double yaw = std::atan2(right, ahead) * kDegPerRad;
    const double level = std::atan2(below, std::hypot(ahead, right)) * kDegPerRad;
    // Cùng một hướng nhìn có hai cách quay tới: thẳng, hoặc quay nửa vòng yaw rồi ngả quá 90°. Lấy cách quay ít hơn.
    const Turn direct{yaw, level - pitchDeg};
    const Turn over{yaw > 0 ? yaw - 180.0 : yaw + 180.0, 180.0 - level - pitchDeg};
    const auto size = [](const Turn& turn) { return std::abs(turn.yaw) + std::abs(turn.pitch); };
    return size(over) < size(direct) ? over : direct;
}
