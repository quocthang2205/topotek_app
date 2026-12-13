#include "connection.h"

#include <cstdlib>
#include <stdexcept>

#include "topotek/serial_transport.h"

namespace cli {
namespace {

std::uint16_t parsePort(const std::string& text, const std::string& name, int lowest) {
    return static_cast<std::uint16_t>(parseRange(text, name, lowest, 65535));
}

// Cờ dòng lệnh thắng biến môi trường, biến môi trường thắng mặc định.
topotek::UdpConfig udpConfig(const Args& args) {
    topotek::UdpConfig config;
    const char* ip = std::getenv("KHT_IP");
    const char* port = std::getenv("KHT_PORT");
    config.deviceIp = args.option("--ip").value_or(ip ? ip : config.deviceIp);
    if (const auto flag = args.option("--port")) {
        config.devicePort = parsePort(*flag, "--port", 1);
    } else if (port) {
        config.devicePort = parsePort(port, "KHT_PORT", 1);
    }
    if (const auto flag = args.option("--local-port")) {
        config.localPort = parsePort(*flag, "--local-port", 0);
    }
    return config;
}

}  // namespace

Link parseLink(const Args& args) {
    Link link;
    link.serialDevice = args.option("--serial");
    if (!link.serialDevice) {
        link.udp = udpConfig(args);
        return link;
    }
    if (link.serialDevice->empty()) {
        throw std::invalid_argument("--serial needs a device path");
    }
    if (args.flag("--ip") || args.flag("--port") || args.flag("--local-port")) {
        throw std::invalid_argument("--serial cannot be combined with --ip, --port or --local-port");
    }
    return link;
}

std::unique_ptr<topotek::Transport> openTransport(const Link& link, std::string& error) {
    if (link.serialDevice) {
        return topotek::SerialTransport::open(*link.serialDevice, error);
    }
    return topotek::UdpTransport::open(link.udp, error);
}

}  // namespace cli
