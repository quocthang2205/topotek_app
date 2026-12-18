// Vòng đời, gửi gói và đưa gimbal về trạng thái đứng yên.
#include "topotek/gimbal.h"

#include <stdexcept>

#include "number.h"
#include "packet_log_queue.h"

namespace topotek {
namespace {

// Lệnh dừng được lặp vì UDP rơi gói; driver ArduPilot cũng gửi dừng 3 lần.
constexpr int kStopRepeats = 3;

}  // namespace

Gimbal::Gimbal(std::unique_ptr<Transport> transport, GimbalOptions options)
    : transport_(std::move(transport)), options_(options), log_(std::make_unique<PacketLogQueue>()) {
    if (!transport_) {
        throw std::invalid_argument("transport is null");
    }
    ioThread_ = std::thread([this] { ioLoop(); });
}

Gimbal::~Gimbal() {
    try {
        stopActiveOutputs();
    } catch (...) {
        // Destructor không được ném; vẫn phải dừng luồng IO.
    }
    closing_ = true;
    ioThread_.join();
}

void Gimbal::stopActiveOutputs() {
    std::lock_guard<std::mutex> lock(motionMutex_);
    if (trackingActive_) {
        sendRepeated('D', "TRC", "01");
    }
    if (rateActive_ || trackingActive_) {
        sendRepeated('G', "PTZ", "00");
    }
    if (zoomActive_) {
        sendRepeated('M', "ZMC", "00");
    }
    if (focusActive_) {
        sendRepeated('M', "FCC", "00");
    }
    if (apertureActive_) {
        sendRepeated('M', "APC", "00");
    }
    for (std::size_t camera = 0; camera < dzoomHeld_.size(); ++camera) {
        if (dzoomHeld_[camera]) {
            sendRepeated('D', "DZM", std::to_string(camera) + "0E");
        }
    }
    if (lrfActive_) {
        sendRepeated('E', "LRF", "00");
    }
    if (gyroStreamActive_) {
        sendWrite('G', "GIA", "00");
    }
    if (encoderStreamActive_) {
        sendWrite('G', "GAA", "00");
    }
}

bool Gimbal::sendPacket(const std::string& packet) {
    std::lock_guard<std::mutex> lock(sendMutex_);
    // Chỉ xếp hàng, không chờ logger. Xếp trước khi gửi để phản hồi không lên log trước câu hỏi.
    logPacket(true, packet);
    if (const auto frame = parseFrame(packet); frame && frame->rw == 'w') {
        std::lock_guard<std::mutex> waitLock(waitMutex_);
        writtenKeys_.insert(frame->dst + frame->id);
    }
    const bool sent = transport_->send(packet);
    if (!sent) {
        std::lock_guard<std::mutex> dataLock(dataMutex_);
        ++stats_.sendFailures;
    }
    return sent;
}

bool Gimbal::sendWrite(char dst, std::string_view id, std::string_view data) {
    return sendPacket(buildFrame(options_.source, dst, 'w', id, data));
}

bool Gimbal::sendRepeated(char dst, std::string_view id, std::string_view data) {
    bool anySent = false;
    for (int i = 0; i < kStopRepeats; ++i) {
        anySent = sendWrite(dst, id, data) || anySent;
    }
    return anySent;
}

bool Gimbal::sendContinuous(bool& active, bool starts, char dst, std::string_view id,
                            std::string_view data) {
    std::lock_guard<std::mutex> lock(motionMutex_);
    if (starts) {
        active = true;  // đặt trước khi gửi: gửi lỗi nửa chừng vẫn được dừng khi hủy
        return sendWrite(dst, id, data);
    }
    const bool sent = sendRepeated(dst, id, data);
    active = active && !sent;
    return sent;
}

bool Gimbal::sendMotion(char dst, std::string_view id, std::string_view data, bool steers) {
    bool sent = false;
    {
        std::lock_guard<std::mutex> lock(motionMutex_);
        ++motionEpoch_;
        steerEpoch_ += steers ? 1 : 0;
        sent = sendWrite(dst, id, data);
    }
    motionChanged_.notify_all();
    return sent;
}

}  // namespace topotek
