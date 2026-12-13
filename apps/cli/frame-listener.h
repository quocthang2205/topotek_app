// Gắn frame handler trong một phạm vi. Gỡ bằng destructor để handler không tham chiếu biến đã hủy.
#pragma once

#include <utility>

#include "topotek/gimbal.h"

namespace cli {

class FrameListener {
public:
    FrameListener(topotek::Gimbal& gimbal, topotek::Gimbal::FrameHandler handler) : gimbal_(gimbal) {
        gimbal_.setFrameHandler(std::move(handler));
    }
    ~FrameListener() { gimbal_.setFrameHandler(nullptr); }  // chờ handler đang chạy xong
    FrameListener(const FrameListener&) = delete;
    FrameListener& operator=(const FrameListener&) = delete;

private:
    topotek::Gimbal& gimbal_;
};

}  // namespace cli
