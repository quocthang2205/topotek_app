// Đường tới gimbal theo cờ dòng lệnh và biến môi trường: UDP (mặc định) hoặc serial.
#pragma once

#include <memory>
#include <optional>
#include <string>

#include "args.h"
#include "topotek/udp_transport.h"

namespace cli {

struct Link {
    std::optional<std::string> serialDevice;
    topotek::UdpConfig udp;
    char source() const { return serialDevice ? 'U' : 'P'; }  // địa chỉ nguồn trong gói
};

// Không mở gì. Ném std::invalid_argument khi cờ sai hoặc trộn cờ serial với cờ UDP.
Link parseLink(const Args& args);
// Mở socket hoặc cổng, không gửi gì. nullptr: lý do nằm trong `error`.
std::unique_ptr<topotek::Transport> openTransport(const Link& link, std::string& error);

}  // namespace cli
