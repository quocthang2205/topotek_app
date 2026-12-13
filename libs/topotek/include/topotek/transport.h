// Kênh truyền gói tới gimbal: UDP (mỗi datagram một gói) hoặc UART (luồng byte được cắt thành gói).
#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace topotek {

using Millis = std::chrono::milliseconds;

// send() và receive() được gọi đồng thời từ hai luồng khác nhau.
class Transport {
public:
    virtual ~Transport() = default;
    virtual bool send(std::string_view bytes) = 0;
    // Trả một gói; nullopt khi hết thời gian hoặc lỗi. Không được trả về ngay liên tục khi lỗi.
    virtual std::optional<std::string> receive(Millis timeout) = 0;
};

}  // namespace topotek
