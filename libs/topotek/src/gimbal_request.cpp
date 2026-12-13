// Gửi rồi chờ gói khớp. Người chờ được đăng ký trước khi gửi nên không lỡ phản hồi.
#include <algorithm>

#include "topotek/gimbal.h"

namespace topotek {

bool Gimbal::onIoThread() const {
    return std::this_thread::get_id() == ioThread_.get_id();
}

bool Gimbal::exchange(const std::function<bool()>& send, Millis timeout, const FrameMatcher& onFrame) {
    // Chờ ngay trên luồng IO sẽ không bao giờ nhận được gói.
    if (onIoThread()) {
        return false;
    }
    Waiter waiter;
    std::unique_lock<std::mutex> lock(waitMutex_);
    const auto position = waiters_.insert(waiters_.end(), &waiter);
    // Gỡ đăng ký kể cả khi onFrame ném lỗi.
    struct Unregister {
        std::unique_lock<std::mutex>& lock;
        std::list<Waiter*>& waiters;
        std::list<Waiter*>::iterator position;
        ~Unregister() {
            if (!lock.owns_lock()) {
                lock.lock();
            }
            waiters.erase(position);
        }
    } guard{lock, waiters_, position};

    if (send) {
        lock.unlock();
        if (!send()) {
            return false;
        }
        lock.lock();
    }
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (true) {
        while (!waiter.frames.empty()) {
            const Frame frame = std::move(waiter.frames.front());
            waiter.frames.pop_front();
            lock.unlock();  // callback chạy trên luồng của người gọi, không giữ khóa
            const bool done = onFrame(frame);
            lock.lock();
            if (done) {
                return true;
            }
            // Luồng phát liên tục không được kéo dài thời gian chờ.
            if (std::chrono::steady_clock::now() >= deadline || aborted_) {
                return false;
            }
        }
        const auto woken = [&] { return !waiter.frames.empty() || aborted_; };
        if (aborted_ || !frameArrived_.wait_until(lock, deadline, woken)) {
            return false;
        }
    }
}

void Gimbal::abortWaits() {
    {
        std::lock_guard<std::mutex> lock(motionMutex_);
        aborted_ = true;
        ++motionEpoch_;  // đánh thức và hủy gotoWait/bench đang chờ giữa hai bước
    }
    motionChanged_.notify_all();
    {
        // Khóa rỗng: người chờ đang kiểm điều kiện không được lỡ thông báo.
        std::lock_guard<std::mutex> lock(waitMutex_);
    }
    frameArrived_.notify_all();
}

std::optional<Frame> Gimbal::request(char dst, std::string_view id, std::string_view data,
                                     const std::vector<std::string>& expect, std::size_t minLength,
                                     Millis timeout) {
    const std::string packet = buildFrame(options_.source, dst, 'r', id, data);
    if (onIoThread()) {
        return std::nullopt;
    }
    std::lock_guard<std::mutex> serial(requestMutex_);
    const std::string key = dst + std::string(id);
    std::chrono::steady_clock::time_point sendNotBefore{};
    {
        std::lock_guard<std::mutex> lock(waitMutex_);
        // Đã hỏi ID này: bản lặp của phản hồi cũ có thể còn trên đường và giống hệt phản hồi mới. Chờ
        // hết cửa sổ lặp rồi mới gửi: bản lặp đến lúc chưa ai chờ, còn phản hồi mới giống hệt (SDC
        // 00 và 01, hỏi lại y nguyên) không bị lọc mất.
        if (!askedKeys_.insert(key).second) {
            sendNotBefore = lastPacketAt_ + options_.duplicateWindow;
        }
    }
    std::this_thread::sleep_until(sendNotBefore);
    std::optional<Frame> reply;
    exchange([&] { return sendPacket(packet); }, timeout, [&](const Frame& frame) {
        // Gói giống hệt câu hỏi (máy thật trả vậy cho IMG, đường serial bị nối vòng cũng vậy) không
        // cho biết gì: nhận nó sẽ in chính dữ liệu mình gửi đi như một giá trị đọc được.
        const bool echo = frame.src == options_.source && frame.dst == dst && frame.rw == 'r' &&
                          frame.id == id && frame.data == data;
        // Gói 'w' mang ID mình từng ghi là echo hay xác nhận của lệnh ghi, chỉ nhắc lại thứ mình gửi.
        // Không đòi 'r' cho mọi ID: máy thật trả câu đọc SDC bằng 'w'.
        bool writeEcho = false;
        if (frame.rw == 'w') {
            std::lock_guard<std::mutex> lock(waitMutex_);
            writeEcho = writtenKeys_.count(dst + frame.id) > 0;
        }
        // VSN của module D và M cùng ID: trả lời muộn của module này không phải của module kia.
        // Gói không đổi chỗ địa chỉ thì module nằm ở dst.
        const bool sameModule = (frame.src == options_.source ? frame.dst : frame.src) == dst;
        const bool matches = !echo && !writeEcho && sameModule &&
                             std::find(expect.begin(), expect.end(), frame.id) != expect.end() &&
                             frame.data.size() >= minLength;
        if (matches) {
            reply = frame;
        }
        return matches;
    });
    return reply;
}

}  // namespace topotek
