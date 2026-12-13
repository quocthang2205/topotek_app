// Chuyển gói tới logger của ứng dụng trên một luồng riêng: logger chậm hoặc kẹt (stderr không ai đọc,
// ổ đĩa treo) không được giữ chân luồng gửi, nhất là khi luồng đó còn phải gửi lệnh dừng.
#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include "topotek/transport.h"
#include "topotek/types.h"

namespace topotek {

class PacketLogQueue {
public:
    using Logger = std::function<void(const RawPacket&)>;

    PacketLogQueue() = default;
    ~PacketLogQueue();  // giao nốt các gói đang chờ rồi mới dừng luồng
    PacketLogQueue(const PacketLogQueue&) = delete;
    PacketLogQueue& operator=(const PacketLogQueue&) = delete;

    void push(bool outgoing, const std::string& bytes);  // không bao giờ chờ logger
    void setLogger(Logger logger);  // trả về khi logger cũ đã nhận xong và không còn được gọi
    bool flush(Millis timeout);     // false: còn gói chưa giao khi hết thời gian
    std::uint64_t dropped() const;  // gói bị bỏ vì hàng đợi đầy

private:
    void run();

    mutable std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<RawPacket> queue_;
    Logger logger_;
    std::uint64_t pushed_ = 0;
    std::uint64_t delivered_ = 0;
    std::uint64_t dropped_ = 0;
    std::uint64_t generation_ = 0;  // tăng mỗi lần đổi logger
    std::uint64_t runningGeneration_ = 0;
    bool running_ = false;  // đang ở trong một lần gọi logger
    bool stopping_ = false;
    std::thread thread_;  // chỉ tạo khi có logger đầu tiên
};

}  // namespace topotek
