// Kiểm dải và làm tròn cho giá trị đến từ người dùng.
#pragma once

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace topotek {

inline void requireRange(long long value, long long low, long long high, const char* name) {
    if (value < low || value > high) {
        throw std::invalid_argument(std::string(name) + " must be in " + std::to_string(low) +
                                    ".." + std::to_string(high));
    }
}

// Nhân rồi làm tròn về số chẵn gần nhất (giống round() của Python), kiểm dải trước khi ép kiểu.
inline std::int64_t scaledInteger(double value, double scale, std::int64_t low, std::int64_t high,
                                  const char* name) {
    const double scaled = std::nearbyint(value * scale);
    if (!std::isfinite(scaled) || scaled < static_cast<double>(low) ||
        scaled > static_cast<double>(high)) {
        throw std::invalid_argument(std::string(name) + " out of range");
    }
    return static_cast<std::int64_t>(scaled);
}

}  // namespace topotek
