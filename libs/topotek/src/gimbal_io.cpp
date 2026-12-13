// Luồng IO duy nhất: nhận gói, lọc trùng, cập nhật telemetry, đánh thức lệnh đang chờ.
#include "topotek/gimbal.h"

#include "decimal.h"
#include "packet_log_queue.h"

namespace topotek {
namespace {

constexpr Millis kReceiveSlice{50};
constexpr std::size_t kMaxQueuedFrames = 1000;

}  // namespace

void Gimbal::ioLoop() {
    while (!closing_) {
        try {
            const auto bytes = transport_->receive(kReceiveSlice);
            if (bytes && !isDuplicate(*bytes)) {
                handlePacket(*bytes);
            }
        } catch (...) {
            // Callback của ứng dụng ném lỗi không được làm chết tiến trình khi gimbal đang chuyển động.
        }
    }
}

bool Gimbal::isDuplicate(const std::string& bytes) {
    const auto now = std::chrono::steady_clock::now();
    {
        std::lock_guard<std::mutex> lock(waitMutex_);
        if (bytes != lastPacket_ || now - lastPacketAt_ >= options_.duplicateWindow) {
            lastPacket_ = bytes;
            lastPacketAt_ = now;
            return false;
        }
    }
    std::lock_guard<std::mutex> lock(dataMutex_);
    ++stats_.duplicates;
    return true;
}

void Gimbal::handlePacket(const std::string& bytes) {
    logPacket(false, bytes);
    const auto frame = parseFrame(bytes);
    {
        std::lock_guard<std::mutex> lock(dataMutex_);
        ++stats_.received;
        if (!frame) {
            ++stats_.rejected;
            return;
        }
        if (frame->id == "ERE") {
            ++stats_.errorReplies;
        }
    }
    updateTelemetry(*frame);
    {
        std::lock_guard<std::mutex> lock(waitMutex_);
        for (Waiter* waiter : waiters_) {
            if (waiter->frames.size() < kMaxQueuedFrames) {
                waiter->frames.push_back(*frame);
            }
        }
    }
    frameArrived_.notify_all();
    std::lock_guard<std::recursive_mutex> lock(handlerMutex_);
    // Gọi bản sao: handler có thể tự thay handler_ trong lúc đang chạy.
    if (const FrameHandler handler = handler_) {
        handler(*frame);
    }
}

void Gimbal::updateTelemetry(const Frame& frame) {
    const auto now = std::chrono::steady_clock::now();
    const auto sample = attitudeFromFrame(frame);
    const auto thermal = frame.id == "TMP" ? decodeThermal(frame.data) : std::nullopt;
    const bool measurement = frame.id == "LRF" && isLrfMeasurement(frame.data);
    const double distance = measurement ? parseDecimal(frame.data).value_or(0.0) : 0.0;

    std::lock_guard<std::mutex> lock(dataMutex_);
    if (sample) {
        auto& slot = sample->mode == AngleMode::Gyro ? telemetry_.gyro : telemetry_.encoder;
        slot = Stamped<Attitude>{sample->attitude, now};
    }
    if (thermal) {
        telemetry_.thermal = Stamped<Thermal>{*thermal, now};
    }
    // Lúc rảnh gimbal vẫn phát 0: chỉ nhận số đo dương.
    if (distance > 0) {
        telemetry_.distanceM = Stamped<double>{distance, now};
    }
}

void Gimbal::logPacket(bool outgoing, const std::string& bytes) {
    log_->push(outgoing, bytes);
}

void Gimbal::setFrameHandler(FrameHandler handler) {
    std::lock_guard<std::recursive_mutex> lock(handlerMutex_);
    handler_ = std::move(handler);
}

void Gimbal::setPacketLogger(PacketLogger logger) {
    log_->setLogger(std::move(logger));
}

bool Gimbal::flushPacketLog(Millis timeout) {
    return log_->flush(timeout);
}

Telemetry Gimbal::telemetry() const {
    std::lock_guard<std::mutex> lock(dataMutex_);
    return telemetry_;
}

Stats Gimbal::stats() const {
    const std::uint64_t dropped = log_->dropped();
    std::lock_guard<std::mutex> lock(dataMutex_);
    Stats stats = stats_;
    stats.logDropped = dropped;
    return stats;
}

}  // namespace topotek
