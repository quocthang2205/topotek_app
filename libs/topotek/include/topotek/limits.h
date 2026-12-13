// Giới hạn góc phần mềm cho lệnh goto.
#pragma once

#include <optional>
#include <string>

namespace topotek {

// Mặc định theo thư viện Python cho KHT30B. PDF của hãng ghi hẹp hơn (yaw ±150, pitch ±90),
// chưa đối chiếu với datasheet của model đang dùng.
struct Limits {
    double yawMin = -280.0;
    double yawMax = 280.0;
    double pitchMin = -30.0;
    double pitchMax = 120.0;
};

// File dạng "key=value" (yaw_min, yaw_max, pitch_min, pitch_max), '#' là chú thích.
// Khóa không ghi giữ mặc định. Lỗi bất kỳ trả nullopt và mô tả trong `error`.
std::optional<Limits> loadLimits(const std::string& path, std::string& error);

}  // namespace topotek
