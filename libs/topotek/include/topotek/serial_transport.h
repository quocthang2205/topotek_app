// Transport qua cổng serial (termios), 115200 8N1.
#pragma once

#include <chrono>
#include <memory>
#include <string>

#include "topotek/stream_framer.h"
#include "topotek/transport.h"

namespace topotek {

class SerialTransport : public Transport {
public:
    // Trả nullptr và ghi lý do vào `error` (không mở được, không phải cổng serial, đang bị tiến
    // trình khác của thư viện này giữ...). Không gửi byte nào.
    static std::unique_ptr<SerialTransport> open(const std::string& device, std::string& error);
    ~SerialTransport() override;
    SerialTransport(const SerialTransport&) = delete;
    SerialTransport& operator=(const SerialTransport&) = delete;

    bool send(std::string_view bytes) override;
    std::optional<std::string> receive(Millis timeout) override;

private:
    explicit SerialTransport(int fd) : fd_(fd) {}

    int fd_;
    StreamFramer framer_;  // chỉ luồng nhận dùng
    std::chrono::steady_clock::time_point lastByteAt_{};
};

}  // namespace topotek
