#include "packet_log_queue.h"

namespace topotek {
namespace {

// Chặn bộ nhớ phình vô hạn khi logger kẹt lâu.
constexpr std::size_t kMaxQueued = 10000;

}  // namespace

PacketLogQueue::~PacketLogQueue() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    changed_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
}

void PacketLogQueue::push(bool outgoing, const std::string& bytes) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!logger_) {
            return;
        }
        if (queue_.size() >= kMaxQueued) {
            ++dropped_;
            return;
        }
        queue_.push_back(RawPacket{outgoing, bytes, std::chrono::system_clock::now()});
        ++pushed_;
    }
    changed_.notify_all();
}

void PacketLogQueue::setLogger(Logger logger) {
    std::unique_lock<std::mutex> lock(mutex_);
    const std::uint64_t queuedBefore = pushed_;
    changed_.wait(lock, [&] { return delivered_ >= queuedBefore; });
    logger_ = std::move(logger);
    ++generation_;
    changed_.wait(lock, [&] { return !running_ || runningGeneration_ == generation_; });
    if (logger_ && !thread_.joinable()) {
        thread_ = std::thread([this] { run(); });
    }
}

bool PacketLogQueue::flush(Millis timeout) {
    std::unique_lock<std::mutex> lock(mutex_);
    const std::uint64_t target = pushed_;
    return changed_.wait_for(lock, timeout, [&] { return delivered_ >= target; });
}

std::uint64_t PacketLogQueue::dropped() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return dropped_;
}

void PacketLogQueue::run() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (true) {
        changed_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
        if (queue_.empty()) {
            return;
        }
        const RawPacket packet = std::move(queue_.front());
        queue_.pop_front();
        const Logger logger = logger_;
        running_ = true;
        runningGeneration_ = generation_;
        lock.unlock();
        try {
            if (logger) {
                logger(packet);
            }
        } catch (...) {
            // Logger ném lỗi không được làm chết tiến trình khi gimbal đang chuyển động.
        }
        lock.lock();
        running_ = false;
        ++delivered_;
        changed_.notify_all();
    }
}

}  // namespace topotek
