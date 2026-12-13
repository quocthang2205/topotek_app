#include "interrupt.h"

#include <signal.h>
#include <unistd.h>

#include <chrono>

namespace cli {
namespace {

using namespace std::chrono_literals;

constexpr long kSignalPollNs = 50'000'000;
constexpr auto kResendPeriod = 200ms;
// Log của lệnh dừng được ghi trước khi ép thoát, nhưng log kẹt không được chặn việc thoát.
constexpr topotek::Millis kLogFlushLimit{500};
// Đủ cho gotoWait/bench tự thoát; lệnh còn kẹt trong một lần chờ dài thì bị kết thúc.
constexpr auto kGracePeriod = 3s;

sigset_t handledSignals() {
    sigset_t set;
    sigemptyset(&set);
    // SIGTSTP (Ctrl+Z) mặc định đóng băng tiến trình trong lúc gimbal vẫn chạy: coi như lệnh dừng.
    for (const int number : {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGTSTP}) {
        sigaddset(&set, number);
    }
    return set;
}

}  // namespace

void Interrupt::blockSignals() {
    const sigset_t set = handledSignals();
    pthread_sigmask(SIG_BLOCK, &set, nullptr);
}

Interrupt::Interrupt(topotek::Gimbal& gimbal) : gimbal_(gimbal) {
    thread_ = std::thread([this] { watch(); });
}

Interrupt::~Interrupt() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        finished_ = true;
    }
    changed_.notify_all();
    thread_.join();
}

void Interrupt::addStop(std::function<void()> stop) {
    std::lock_guard<std::mutex> lock(stopsMutex_);
    stops_.push_back(std::move(stop));
}

void Interrupt::stopAll() {
    gimbal_.stop();
    std::vector<std::function<void()>> stops;
    {
        std::lock_guard<std::mutex> lock(stopsMutex_);
        stops = stops_;
    }
    for (const auto& stop : stops) {
        stop();
    }
}

bool Interrupt::sleepFor(double seconds) {
    std::unique_lock<std::mutex> lock(mutex_);
    return !changed_.wait_for(lock, std::chrono::duration<double>(seconds),
                              [this] { return signal_.load() != 0; });
}

void Interrupt::watch() {
    const sigset_t set = handledSignals();
    const timespec slice{0, kSignalPollNs};
    int number = -1;
    while (number < 0) {
        number = sigtimedwait(&set, nullptr, &slice);
        std::lock_guard<std::mutex> lock(mutex_);
        if (number < 0 && finished_) {
            return;
        }
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        signal_ = number;
    }
    changed_.notify_all();

    const auto deadline = std::chrono::steady_clock::now() + kGracePeriod;
    std::unique_lock<std::mutex> lock(mutex_);
    while (!finished_ && std::chrono::steady_clock::now() < deadline) {
        lock.unlock();
        // Gửi lại: tín hiệu có thể tới ngay trước khi luồng chính gửi lệnh chuyển động.
        stopAll();
        lock.lock();
        changed_.wait_for(lock, kResendPeriod, [this] { return finished_; });
    }
    if (!finished_) {
        lock.unlock();
        stopAll();
        gimbal_.flushPacketLog(kLogFlushLimit);
        _exit(128 + number);  // luồng chính đang chờ lâu; lệnh dừng đã gửi xong
    }
}

}  // namespace cli
