#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <thread>

#include "topotek/udp_transport.h"

namespace topotek {

struct UdpTransport::Peer {
    sockaddr_in address{};
};

UdpTransport::UdpTransport(int fd, std::unique_ptr<Peer> peer, std::uint16_t localPort)
    : fd_(fd), peer_(std::move(peer)), localPort_(localPort) {}

UdpTransport::~UdpTransport() {
    ::close(fd_);
}

std::unique_ptr<UdpTransport> UdpTransport::open(const UdpConfig& config, std::string& error) {
    auto peer = std::make_unique<Peer>();
    peer->address.sin_family = AF_INET;
    peer->address.sin_port = htons(config.devicePort);
    if (config.devicePort == 0 ||
        ::inet_pton(AF_INET, config.deviceIp.c_str(), &peer->address.sin_addr) != 1) {
        error = "invalid device address: " + config.deviceIp + ":" + std::to_string(config.devicePort);
        return nullptr;
    }
    const int fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        error = std::string("cannot create socket: ") + std::strerror(errno);
        return nullptr;
    }
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = htons(config.localPort);
    socklen_t length = sizeof(local);
    if (::bind(fd, reinterpret_cast<sockaddr*>(&local), length) != 0 ||
        ::getsockname(fd, reinterpret_cast<sockaddr*>(&local), &length) != 0) {
        const int failure = errno;
        const std::string port = std::to_string(config.localPort);
        error = failure == EADDRINUSE
                    ? "UDP port " + port + " is already in use (close GroundStation or another instance)"
                    : "cannot bind UDP port " + port + ": " + std::strerror(failure);
        ::close(fd);
        return nullptr;
    }
    return std::unique_ptr<UdpTransport>(new UdpTransport(fd, std::move(peer), ntohs(local.sin_port)));
}

bool UdpTransport::send(std::string_view bytes) {
    // MSG_DONTWAIT: bộ đệm đầy thì báo lỗi, không treo lệnh dừng.
    const auto sent = ::sendto(fd_, bytes.data(), bytes.size(), MSG_DONTWAIT,
                               reinterpret_cast<const sockaddr*>(&peer_->address),
                               sizeof(peer_->address));
    return sent == static_cast<ssize_t>(bytes.size());
}

std::optional<std::string> UdpTransport::receive(Millis timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    char buffer[4096];
    while (true) {
        const auto left = std::chrono::duration_cast<Millis>(deadline - std::chrono::steady_clock::now());
        pollfd descriptor{fd_, POLLIN, 0};
        const int ready = ::poll(&descriptor, 1, static_cast<int>(std::max<long long>(left.count(), 0)));
        if (ready == 0) {
            return std::nullopt;
        }
        if (ready < 0 && errno != EINTR) {
            std::this_thread::sleep_until(deadline);  // tránh vòng lặp nóng khi socket hỏng
            return std::nullopt;
        }
        if (ready > 0) {
            sockaddr_in from{};
            socklen_t length = sizeof(from);
            const auto count = ::recvfrom(fd_, buffer, sizeof(buffer), MSG_DONTWAIT,
                                          reinterpret_cast<sockaddr*>(&from), &length);
            if (count >= 0 && from.sin_addr.s_addr == peer_->address.sin_addr.s_addr) {
                return std::string(buffer, static_cast<std::size_t>(count));
            }
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            return std::nullopt;
        }
    }
}

}  // namespace topotek
