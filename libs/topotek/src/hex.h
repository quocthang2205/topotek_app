// Đổi số và chuỗi hex dùng chung trong thư viện.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace topotek {

// Đúng `digits` chữ số hex hoa; bit cao hơn bị cắt.
inline std::string toHex(std::uint32_t value, int digits) {
    static const char* const kDigits = "0123456789ABCDEF";
    std::string out(static_cast<std::size_t>(digits), '0');
    for (int i = digits - 1; i >= 0; --i, value >>= 4) {
        out[static_cast<std::size_t>(i)] = kDigits[value & 0xF];
    }
    return out;
}

// Chỉ nhận toàn bộ là chữ số hex (không dấu, không khoảng trắng), tối đa 8 ký tự.
inline std::optional<std::uint32_t> parseHex(std::string_view text) {
    if (text.empty() || text.size() > 8) {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (const char c : text) {
        int digit = 0;
        if (c >= '0' && c <= '9') {
            digit = c - '0';
        } else if (c >= 'A' && c <= 'F') {
            digit = c - 'A' + 10;
        } else if (c >= 'a' && c <= 'f') {
            digit = c - 'a' + 10;
        } else {
            return std::nullopt;
        }
        value = (value << 4) | static_cast<std::uint32_t>(digit);
    }
    return value;
}

}  // namespace topotek
