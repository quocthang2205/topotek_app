// Ctrl+C / SIGTERM không chạy destructor, nên CLI tự bắt tín hiệu và gửi lệnh dừng.
//
// Tín hiệu được chặn ở mọi luồng và nhận bằng sigtimedwait trong một luồng riêng: luồng đó được
// phép gọi Gimbal (handler tín hiệu thông thường thì không).
#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "topotek/gimbal.h"

namespace cli {

class Interrupt {
public:
    // Gọi đầu main(), trước khi tạo luồng nào, để mọi luồng thừa hưởng mặt nạ.
    static void blockSignals();

    // gimbal phải sống lâu hơn đối tượng này.
    explicit Interrupt(topotek::Gimbal& gimbal);
    ~Interrupt();
    Interrupt(const Interrupt&) = delete;
    Interrupt& operator=(const Interrupt&) = delete;

    // Lệnh dừng riêng của một chuyển động (zoom, focus, laser...). Đăng ký trước khi bắt đầu.
    void addStop(std::function<void()> stop);
    void stopAll();
    int signalNumber() const { return signal_.load(); }  // 0: chưa bị ngắt
    bool sleepFor(double seconds);                        // false: bị tín hiệu cắt ngang

private:
    void watch();

    topotek::Gimbal& gimbal_;
    std::mutex stopsMutex_;
    std::vector<std::function<void()>> stops_;
    std::mutex mutex_;  // đi cùng changed_
    std::condition_variable changed_;
    bool finished_ = false;
    std::atomic<int> signal_{0};
    std::thread thread_;
};

}  // namespace cli
