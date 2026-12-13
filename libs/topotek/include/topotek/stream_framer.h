// Cắt luồng byte (UART) thành từng gói theo trường độ dài. Thuần bộ nhớ, không IO.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace topotek {

class StreamFramer {
public:
    // Trường độ dài đến từ đường dây nên không tin được: gói khai dài hơn mức này bị coi là rác,
    // để một byte nhiễu không bắt bộ đọc chờ tới 64 KB.
    static constexpr std::size_t kMaxFrame = 1040;
    static constexpr std::size_t kMaxBuffered = 4 * kMaxFrame;

    // Gọi next() tới khi hết sau mỗi lần push; phần vượt kMaxBuffered bị bỏ từ byte cũ nhất.
    void push(std::string_view bytes);
    // Gói đủ độ dài kế tiếp; nullopt: cần thêm byte. Gói sai CRC vẫn được trả ra một lần để bên
    // nhận đếm và ghi log, nhưng chỉ '#' của nó bị bỏ nên gói thật nằm bên trong không bị mất.
    std::optional<std::string> next();
    // Đường dây đã im: gói đang chờ sẽ không bao giờ đủ, bỏ '#' đầu để tìm gói phía sau.
    void skipPartial();
    std::size_t buffered() const { return buffer_.size(); }

private:
    std::string buffer_;
};

}  // namespace topotek
