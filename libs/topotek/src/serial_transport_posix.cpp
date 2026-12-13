#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <thread>

#include "topotek/serial_transport.h"

namespace topotek {
namespace {

using Clock = std::chrono::steady_clock;

// Ở 115200 một byte mất dưới 0,1 ms: im lâu hơn mức này thì gói dở đã bị cụt.
constexpr Millis kIdleGap{50};
// Cổng kẹt không được treo lệnh dừng.
constexpr Millis kSendTimeout{500};

int millisUntil(Clock::time_point when) {
    const auto left = std::chrono::duration_cast<Millis>(when - Clock::now()).count();
    return static_cast<int>(std::max<long long>(left, 0));
}

bool configure(int fd) {
    termios settings{};
    if (::tcgetattr(fd, &settings) != 0) {
        return false;
    }
    ::cfmakeraw(&settings);  // không theo dòng, không echo, không đổi CR/LF: gói có byte nhị phân
    settings.c_iflag &= ~static_cast<tcflag_t>(IXOFF | IXANY);
    settings.c_cflag &= ~static_cast<tcflag_t>(CSIZE | PARENB | CSTOPB | CRTSCTS);
    settings.c_cflag |= CS8 | CLOCAL | CREAD;
    settings.c_cc[VMIN] = 0;
    settings.c_cc[VTIME] = 0;
    if (::cfsetispeed(&settings, B115200) != 0 || ::cfsetospeed(&settings, B115200) != 0 ||
        ::tcsetattr(fd, TCSANOW, &settings) != 0) {
        return false;
    }
    // tcsetattr báo thành công cả khi chỉ áp được một phần: đọc lại cho chắc.
    termios applied{};
    return ::tcgetattr(fd, &applied) == 0 && ::cfgetispeed(&applied) == B115200 &&
           ::cfgetospeed(&applied) == B115200 && (applied.c_cflag & CSIZE) == CS8;
}

}  // namespace

std::unique_ptr<SerialTransport> SerialTransport::open(const std::string& device, std::string& error) {
    // O_NONBLOCK: không chờ tín hiệu carrier. O_NOCTTY: cổng không thành terminal điều khiển.
    const int fd = ::open(device.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        error = "cannot open " + device + ": " + std::strerror(errno);
        if (errno == EACCES) {
            error += " (add your user to the dialout group, then log in again)";
        }
        return nullptr;
    }
    std::unique_ptr<SerialTransport> transport(new SerialTransport(fd));  // đóng fd ở mọi đường lỗi
    if (::isatty(fd) != 1) {
        error = device + " is not a serial port";
    } else if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        // Khóa trước khi đổi cấu hình cổng, để không phá phiên đang chạy.
        error = device + " is already in use";
    } else if (!configure(fd)) {
        error = "cannot set " + device + " to 115200 8N1";
    } else {
        ::tcflush(fd, TCIFLUSH);  // byte cũ còn trong bộ đệm không phải trả lời cho phiên này
        return transport;
    }
    return nullptr;
}

SerialTransport::~SerialTransport() {
    // Không trả lại cấu hình cũ: đổi tốc độ lúc lệnh dừng còn đang truyền sẽ làm hỏng lệnh đó.
    ::close(fd_);
}

bool SerialTransport::send(std::string_view bytes) {
    const auto deadline = Clock::now() + kSendTimeout;
    while (!bytes.empty()) {
        const auto count = ::write(fd_, bytes.data(), bytes.size());
        if (count > 0) {
            bytes.remove_prefix(static_cast<std::size_t>(count));
            continue;
        }
        if ((count < 0 && errno != EAGAIN && errno != EINTR) || Clock::now() >= deadline) {
            return false;
        }
        pollfd descriptor{fd_, POLLOUT, 0};
        ::poll(&descriptor, 1, millisUntil(deadline));
    }
    return true;
}

std::optional<std::string> SerialTransport::receive(Millis timeout) {
    const auto deadline = Clock::now() + timeout;
    char chunk[512];
    while (true) {
        if (auto packet = framer_.next()) {
            return packet;
        }
        const bool partial = framer_.buffered() > 0;
        pollfd descriptor{fd_, POLLIN, 0};
        const int ready = ::poll(&descriptor, 1,
                                 millisUntil(partial ? std::min(deadline, lastByteAt_ + kIdleGap) : deadline));
        if (ready > 0) {
            const auto count = ::read(fd_, chunk, sizeof(chunk));
            if (count > 0) {
                framer_.push({chunk, static_cast<std::size_t>(count)});
                lastByteAt_ = Clock::now();
            } else if (count == 0 || (errno != EAGAIN && errno != EINTR)) {
                std::this_thread::sleep_until(deadline);  // rút cáp: tránh vòng lặp nóng
                return std::nullopt;
            }
        } else if (ready == 0 && partial && Clock::now() - lastByteAt_ >= kIdleGap) {
            // Chỉ kết luận gói cụt khi poll xác nhận không còn byte nào đang đợi.
            framer_.skipPartial();
            continue;
        } else if (ready < 0 && errno != EINTR) {
            std::this_thread::sleep_until(deadline);
            return std::nullopt;
        }
        if (Clock::now() >= deadline) {
            return framer_.next();
        }
    }
}

}  // namespace topotek
