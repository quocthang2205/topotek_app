#include "fake_gimbal.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <deque>

namespace topotek::fake {
namespace {

using Clock = std::chrono::steady_clock;
constexpr std::chrono::milliseconds kStreamPeriod{100};  // khoảng 10 Hz

struct Outgoing {
    Clock::time_point due;
    std::string bytes;
};

}  // namespace

FakeGimbal::FakeGimbal(Options options) : options_(options) {}

FakeGimbal::~FakeGimbal() {
    stop();
}

bool FakeGimbal::start(std::string& error) {
    fd_ = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(options_.port);
    socklen_t length = sizeof(address);
    if (fd_ < 0 || ::bind(fd_, reinterpret_cast<sockaddr*>(&address), length) != 0 ||
        ::getsockname(fd_, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        error = std::string("cannot bind 127.0.0.1: ") + std::strerror(errno);
        stop();
        return false;
    }
    port_ = ntohs(address.sin_port);
    stopping_ = false;
    thread_ = std::thread([this] { run(); });
    return true;
}

void FakeGimbal::stop() {
    stopping_ = true;
    if (thread_.joinable()) {
        thread_.join();
    }
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

std::vector<std::string> FakeGimbal::received() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return received_;
}

void FakeGimbal::run() {
    Model model(options_.model);
    std::deque<Outgoing> queue;
    sockaddr_in peer{};
    bool hasPeer = false;
    int requests = 0;
    auto nextPush = Clock::now();
    const auto enqueue = [&](std::string bytes, Clock::time_point due) {
        if (options_.corruptCrc) {
            bytes.back() = bytes.back() == '0' ? '1' : '0';
        }
        queue.push_back({due, bytes});
        if (options_.duplicate) {
            queue.push_back({due, bytes});
        }
    };

    while (!stopping_) {
        pollfd descriptor{fd_, POLLIN, 0};
        if (::poll(&descriptor, 1, 2) > 0) {
            char buffer[4096];
            socklen_t length = sizeof(peer);
            const auto count = ::recvfrom(fd_, buffer, sizeof(buffer), 0,
                                          reinterpret_cast<sockaddr*>(&peer), &length);
            if (count > 0) {
                hasPeer = true;
                const std::string bytes(buffer, static_cast<std::size_t>(count));
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    received_.push_back(bytes);
                }
                const bool dropped = options_.dropEvery > 0 && ++requests % options_.dropEvery == 0;
                if (const auto frame = parseFrame(bytes); frame && !dropped) {
                    for (const auto& reply : model.handle(*frame)) {
                        enqueue(reply, Clock::now() + options_.delay);
                    }
                }
            }
        }
        if (hasPeer && Clock::now() >= nextPush) {
            nextPush = Clock::now() + kStreamPeriod;
            for (const auto& packet : model.streamPackets()) {
                enqueue(packet, Clock::now());
            }
            if (options_.thermalPush) {
                enqueue(model.thermalPacket(), Clock::now());
            }
        }
        while (!queue.empty() && queue.front().due <= Clock::now()) {
            ::sendto(fd_, queue.front().bytes.data(), queue.front().bytes.size(), 0,
                     reinterpret_cast<const sockaddr*>(&peer), sizeof(peer));
            queue.pop_front();
        }
    }
}

}  // namespace topotek::fake
