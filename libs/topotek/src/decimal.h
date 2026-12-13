// Đọc số thập phân trong gói LRF/LON/LAT, không phụ thuộc locale.
#pragma once

#include <charconv>
#include <cmath>
#include <optional>
#include <string_view>

namespace topotek {

inline std::optional<double> parseDecimal(std::string_view text) {
    double value = 0;
    const char* end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc() || result.ptr != end || !std::isfinite(value)) {
        return std::nullopt;
    }
    return value;
}

// Gói LRF mang kết quả đo luôn có dấu chấm ("00123.4", "ERR.---"). Data không có dấu chấm là echo
// của lệnh ghi ("00".."03"); đọc nó như số thì một lần đo hỏng sẽ báo 2.0 m.
inline bool isLrfMeasurement(std::string_view data) {
    return data.find('.') != std::string_view::npos;
}

}  // namespace topotek
