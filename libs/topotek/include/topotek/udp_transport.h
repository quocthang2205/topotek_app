// Transport qua UDP (POSIX socket).
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "topotek/transport.h"

namespace topotek {

struct UdpConfig {
    std::string deviceIp = "192.168.144.108";
    std::uint16_t devicePort = 9003;
    std::uint16_t localPort = 9004;  // 0: hệ điều hành tự chọn (dùng cho test)
};

class UdpTransport : public Transport {
public:
    // Trả nullptr và ghi lý do vào `error` (IP sai, cổng đang bị chiếm...). Không gửi gói nào.
    static std::unique_ptr<UdpTransport> open(const UdpConfig& config, std::string& error);
    ~UdpTransport() override;
    UdpTransport(const UdpTransport&) = delete;
    UdpTransport& operator=(const UdpTransport&) = delete;

    bool send(std::string_view bytes) override;
    // Bỏ gói đến từ IP khác IP gimbal.
    std::optional<std::string> receive(Millis timeout) override;
    std::uint16_t localPort() const { return localPort_; }

private:
    struct Peer;
    UdpTransport(int fd, std::unique_ptr<Peer> peer, std::uint16_t localPort);

    int fd_;
    std::unique_ptr<Peer> peer_;
    std::uint16_t localPort_;
};

}  // namespace topotek
