// Khung gói Topotek: dựng và đọc. Thuần xử lý chuỗi byte, không IO.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace topotek {

// Gói TMP do gimbal tự phát không có ký tự r/w; dùng giá trị này để biểu diễn.
constexpr char kNoRw = '\0';
constexpr std::size_t kMaxDataLength = 0xFFFF;

struct Frame {
    char src = 'P';
    char dst = 'G';
    char rw = 'w';
    std::string id;
    std::string data;  // có thể chứa byte nhị phân (GPS, UAV)
};

// Hai ký tự hex hoa: tổng mọi byte của body, lấy 8 bit thấp.
std::string checksum(std::string_view body);

// Ném std::invalid_argument nếu id không đúng 3 ký tự hoặc data quá dài.
std::string buildFrame(char src, char dst, char rw, std::string_view id, std::string_view data);

// Số byte của cả gói bắt đầu tại bytes[0], tính theo header và trường độ dài (chưa kiểm CRC).
// nullopt: chưa đủ byte để biết; 0: bytes[0] không phải đầu gói.
std::optional<std::size_t> frameSize(std::string_view bytes);

// Đọc gói đầu tiên bắt đầu bằng '#'. Gói cụt, sai CRC hoặc sai độ dài trả nullopt.
std::optional<Frame> parseFrame(std::string_view bytes);

}  // namespace topotek
