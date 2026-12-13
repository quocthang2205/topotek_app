// Gimbal thật nối qua UDP loopback tới fake gimbal. Chỉ dùng 127.0.0.1.
#pragma once

#include <memory>
#include <stdexcept>

#include "fake_gimbal.h"
#include "topotek/gimbal.h"
#include "topotek/udp_transport.h"

namespace test {

struct FakeRig {
    topotek::fake::FakeGimbal fake;
    std::unique_ptr<topotek::Gimbal> gimbal;

    explicit FakeRig(topotek::fake::Options options = {}, topotek::GimbalOptions gimbalOptions = {})
        : fake(options) {
        std::string error;
        if (!fake.start(error)) {
            throw std::runtime_error(error);
        }
        auto transport = topotek::UdpTransport::open({"127.0.0.1", fake.port(), 0}, error);
        if (!transport) {
            throw std::runtime_error(error);
        }
        gimbal = std::make_unique<topotek::Gimbal>(std::move(transport), gimbalOptions);
    }
    topotek::Gimbal* operator->() { return gimbal.get(); }

    // Các gói fake đã nhận có ID cho trước.
    std::vector<std::string> received(const std::string& id) const {
        std::vector<std::string> out;
        for (const auto& bytes : fake.received()) {
            const auto frame = topotek::parseFrame(bytes);
            if (frame && frame->id == id) {
                out.push_back(frame->data);
            }
        }
        return out;
    }
};

}  // namespace test
