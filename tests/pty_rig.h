// Gimbal giả ở đầu master của một pseudo-terminal: đầu slave đóng vai cổng serial. Không mở thiết bị thật.
#pragma once

#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "fake_model.h"
#include "topotek/stream_framer.h"
#include "wait_until.h"

namespace test {

// Một cặp pty. `holder` giữ đầu slave để master không báo đứt khi phía được test đóng cổng.
struct Pty {
    int master = -1;
    int holder = -1;
    std::string path;

    Pty() : master(::posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC)) {
        char name[128];
        if (master < 0 || ::grantpt(master) != 0 || ::unlockpt(master) != 0 ||
            ::ptsname_r(master, name, sizeof(name)) != 0) {
            throw std::runtime_error("cannot create a pseudo-terminal");
        }
        path = name;
        holder = ::open(name, O_RDWR | O_NOCTTY | O_CLOEXEC);
        if (holder < 0) {
            throw std::runtime_error("cannot open the pseudo-terminal slave");
        }
    }
    ~Pty() {
        closeMaster();
        ::close(holder);
    }
    Pty(const Pty&) = delete;
    Pty& operator=(const Pty&) = delete;

    void closeMaster() {
        if (master >= 0) {
            ::close(master);
            master = -1;
        }
    }
    void write(const std::string& bytes) const {
        std::size_t done = 0;
        while (done < bytes.size()) {
            const auto count = ::write(master, bytes.data() + done, bytes.size() - done);
            if (count <= 0) {
                return;
            }
            done += static_cast<std::size_t>(count);
        }
    }
    // Đọc những gì phía slave đã gửi, chờ tới khi đủ `size` byte hoặc hết 2 s.
    std::string read(std::size_t size) const {
        std::string out;
        char buffer[512];
        waitUntil([&] {
            pollfd descriptor{master, POLLIN, 0};
            if (::poll(&descriptor, 1, 5) > 0) {
                const auto count = ::read(master, buffer, sizeof(buffer));
                if (count > 0) {
                    out.append(buffer, static_cast<std::size_t>(count));
                }
            }
            return out.size() >= size;
        });
        return out;
    }
};

// Trả lời bằng Model của fake gimbal. `noisy`: cắt trả lời ở điểm ngẫu nhiên và chèn rác giữa các gói.
class SerialFake {
public:
    explicit SerialFake(bool noisy = false) : noisy_(noisy) {
        // Raw ngay từ đầu để không byte nào bị terminal echo hoặc đổi trước khi phía client mở cổng.
        termios settings{};
        ::tcgetattr(pty_.holder, &settings);
        ::cfmakeraw(&settings);
        ::tcsetattr(pty_.holder, TCSANOW, &settings);
        thread_ = std::thread([this] { run(); });
    }
    ~SerialFake() {
        stopping_ = true;
        thread_.join();
    }

    const std::string& path() const { return pty_.path; }
    std::vector<std::string> received() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return received_;
    }
    // Số gói đã nhận có src, ID và data cho trước.
    int count(char src, const std::string& id, const std::string& data) const {
        int total = 0;
        for (const auto& bytes : received()) {
            const auto frame = topotek::parseFrame(bytes);
            total += frame && frame->src == src && frame->id == id && frame->data == data ? 1 : 0;
        }
        return total;
    }

private:
    void send(const std::string& packet) {
        if (!noisy_) {
            pty_.write(packet);
            return;
        }
        // Rác gồm cả một đầu gói giả khai rất dài: bộ đọc phải tự đồng bộ lại.
        static const char* const kNoise[] = {"\x01\xff junk", "###", "#tPPDFF", "#T", "\r\n#tpXXZ"};
        std::string bytes = kNoise[random_() % 5] + packet;
        for (std::size_t done = 0; done < bytes.size();) {
            const std::size_t step = 1 + random_() % 7;
            pty_.write(bytes.substr(done, step));
            done += step;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    void run() {
        topotek::fake::Model model({});
        topotek::StreamFramer framer;
        char buffer[512];
        while (!stopping_) {
            pollfd descriptor{pty_.master, POLLIN, 0};
            if (::poll(&descriptor, 1, 5) <= 0) {
                continue;
            }
            const auto count = ::read(pty_.master, buffer, sizeof(buffer));
            if (count <= 0) {
                continue;
            }
            framer.push({buffer, static_cast<std::size_t>(count)});
            while (const auto packet = framer.next()) {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    received_.push_back(*packet);
                }
                if (const auto frame = topotek::parseFrame(*packet)) {
                    for (const auto& reply : model.handle(*frame)) {
                        send(reply);
                        send(reply);  // máy thật gửi mỗi gói 2 lần qua UDP; serial chưa đo
                    }
                }
            }
        }
    }

    Pty pty_;
    const bool noisy_;
    std::mt19937 random_{7};
    mutable std::mutex mutex_;
    std::vector<std::string> received_;
    std::atomic<bool> stopping_{false};
    std::thread thread_;
};

}  // namespace test
