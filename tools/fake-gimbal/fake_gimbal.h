// UDP responder giả, chỉ bind 127.0.0.1.
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "fake_model.h"

namespace topotek::fake {

struct Options {
    std::uint16_t port = 0;  // 0: hệ điều hành tự chọn
    ModelOptions model;
    bool duplicate = true;  // máy thật gửi mỗi gói 2 lần
    bool corruptCrc = false;
    int dropEvery = 0;  // bỏ yêu cầu thứ N, 2N, ... (0: không bỏ)
    std::chrono::milliseconds delay{0};
    bool thermalPush = false;
};

class FakeGimbal {
public:
    explicit FakeGimbal(Options options = {});
    ~FakeGimbal();
    FakeGimbal(const FakeGimbal&) = delete;
    FakeGimbal& operator=(const FakeGimbal&) = delete;

    bool start(std::string& error);
    void stop();
    std::uint16_t port() const { return port_; }
    std::vector<std::string> received() const;

private:
    void run();

    const Options options_;
    int fd_ = -1;
    std::uint16_t port_ = 0;
    mutable std::mutex mutex_;  // received_
    std::vector<std::string> received_;
    std::atomic<bool> stopping_{false};
    std::thread thread_;
};

}  // namespace topotek::fake
