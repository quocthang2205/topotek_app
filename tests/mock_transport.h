// Transport trong bộ nhớ: ghi lại byte gửi ra, bơm byte nhận vào. Không mở socket.
#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "topotek/gimbal.h"

namespace test {

struct MockState {
    std::mutex mutex;
    std::condition_variable arrived;
    std::deque<std::string> inbox;
    std::vector<std::string> sent;
    // Đặt trước khi có lệnh gửi: trả về các gói phản hồi cho một gói vừa gửi.
    std::function<std::vector<std::string>(const std::string&)> respond;
    bool failSend = false;

    void push(const std::string& packet) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            inbox.push_back(packet);
        }
        arrived.notify_all();
    }
    std::vector<std::string> takeSent() {
        std::lock_guard<std::mutex> lock(mutex);
        std::vector<std::string> out;
        out.swap(sent);
        return out;
    }
};

class MockTransport : public topotek::Transport {
public:
    explicit MockTransport(std::shared_ptr<MockState> state) : state_(std::move(state)) {}

    bool send(std::string_view bytes) override {
        const std::string packet(bytes);
        std::function<std::vector<std::string>(const std::string&)> respond;
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            state_->sent.push_back(packet);
            if (state_->failSend) {
                return false;
            }
            respond = state_->respond;
        }
        if (respond) {
            for (const auto& reply : respond(packet)) {
                state_->push(reply);
            }
        }
        return true;
    }

    std::optional<std::string> receive(topotek::Millis timeout) override {
        std::unique_lock<std::mutex> lock(state_->mutex);
        if (!state_->arrived.wait_for(lock, timeout, [&] { return !state_->inbox.empty(); })) {
            return std::nullopt;
        }
        std::string packet = std::move(state_->inbox.front());
        state_->inbox.pop_front();
        return packet;
    }

private:
    std::shared_ptr<MockState> state_;
};

struct Rig {
    std::shared_ptr<MockState> mock = std::make_shared<MockState>();
    std::unique_ptr<topotek::Gimbal> gimbal;

    explicit Rig(topotek::GimbalOptions options = {}) {
        gimbal = std::make_unique<topotek::Gimbal>(std::make_unique<MockTransport>(mock), options);
    }
    topotek::Gimbal& operator*() { return *gimbal; }
    topotek::Gimbal* operator->() { return gimbal.get(); }
};

// CRC tính độc lập với thư viện để test không tự xác nhận chính nó.
inline std::string packet(const std::string& body) {
    unsigned sum = 0;
    for (const char c : body) {
        sum += static_cast<unsigned char>(c);
    }
    static const char* const kDigits = "0123456789ABCDEF";
    return body + kDigits[(sum >> 4) & 0xF] + kDigits[sum & 0xF];
}

inline std::vector<std::string> packets(const std::vector<std::string>& bodies) {
    std::vector<std::string> out;
    for (const auto& body : bodies) {
        out.push_back(packet(body));
    }
    return out;
}

}  // namespace test

// Kiểm đúng các gói (không kèm CRC) mà một lệnh gửi ra.
#define CHECK_SENT(rig, ...) CHECK_EQ((rig).mock->takeSent(), test::packets({__VA_ARGS__}))
