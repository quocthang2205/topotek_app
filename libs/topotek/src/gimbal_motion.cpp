// Đọc góc, luồng góc và các lệnh chuyển động gimbal.
#include <stdexcept>

#include "hex.h"
#include "number.h"
#include "topotek/gimbal.h"

namespace topotek {
namespace {

constexpr int kAttitudeAttempts = 3;  // UDP thỉnh thoảng rơi yêu cầu hoặc phản hồi
constexpr Millis kWatchSlice{100};

void checkAxis(const std::optional<double>& value, double low, double high, const char* name,
               bool force) {
    // So sánh phủ định để NaN cũng bị từ chối.
    if (value && !force && !(*value >= low && *value <= high)) {
        throw std::invalid_argument(std::string(name) + " is outside the configured limits (use force)");
    }
}

}  // namespace

std::optional<Attitude> Gimbal::attitude(AngleMode mode, Millis timeout) {
    const bool gyro = mode == AngleMode::Gyro;
    // Trên máy thật hỏi GIC nhưng phản hồi mang ID GIA.
    const std::vector<std::string> expect = gyro ? std::vector<std::string>{"GIA", "GIC"}
                                                 : std::vector<std::string>{"GAC"};
    for (int attempt = 0; attempt < kAttitudeAttempts; ++attempt) {
        const auto reply = request('G', gyro ? "GIC" : "GAC", "00", expect, 12, timeout / 2);
        if (reply) {
            if (const auto value = decodeAttitude(reply->data)) {
                return value;
            }
        }
    }
    return std::nullopt;
}

bool Gimbal::stream(bool on, bool gyro, bool encoder) {
    const char* value = on ? "01" : "00";
    bool sent = true;
    if (gyro) {
        sent = sendContinuous(gyroStreamActive_, on, 'G', "GIA", value) && sent;
    }
    if (encoder) {
        sent = sendContinuous(encoderStreamActive_, on, 'G', "GAA", value) && sent;
    }
    return sent;
}

bool Gimbal::watch(Millis duration, const SampleHandler& onSample) {
    if (onIoThread()) {
        return false;
    }
    const auto deadline = std::chrono::steady_clock::now() + duration;
    if (!stream(true)) {
        stream(false);
        return false;
    }
    bool wanted = true;
    // abortWaits() làm exchange trả về ngay: không kiểm thì vòng này quay không tới hết hạn.
    while (wanted && !aborted_ && std::chrono::steady_clock::now() < deadline) {
        exchange({}, kWatchSlice, [&](const Frame& frame) {
            const auto sample = attitudeFromFrame(frame);
            if (sample && wanted) {
                wanted = onSample(sample->mode, sample->attitude);
            }
            return !wanted;
        });
    }
    return stream(false);
}

bool Gimbal::stop() {
    bool sent = false;
    {
        std::lock_guard<std::mutex> lock(motionMutex_);
        ++motionEpoch_;
        ++steerEpoch_;
        // Bỏ bám trước khi dừng trục, nếu không gimbal lại xoay theo mục tiêu ngay sau gói dừng.
        if (trackingActive_) {
            trackingActive_ = !sendRepeated('D', "TRC", "01");
        }
        sent = sendRepeated('G', "PTZ", "00");
        rateActive_ = rateActive_ && !sent;
    }
    motionChanged_.notify_all();
    return sent;
}

bool Gimbal::home() {
    return sendMotion('G', "PTZ", "05");
}

bool Gimbal::down90() {
    return sendMotion('G', "PTZ", "0A");
}

bool Gimbal::yawMode(YawMode mode) {
    return sendMotion('G', "PTZ", toHex(static_cast<std::uint32_t>(mode), 2), false);
}

bool Gimbal::calibrate() {
    return sendMotion('G', "PTZ", "09");
}

bool Gimbal::motor(bool on) {
    return sendMotion('G', "GMS", on ? "01" : "00", false);
}

bool Gimbal::rate(int yawSpeed, int pitchSpeed) {
    return sendMoving("GSM", encodeS8(yawSpeed) + encodeS8(pitchSpeed));
}

bool Gimbal::jog(JogDir direction) {
    return sendMoving("PTZ", toHex(static_cast<std::uint32_t>(direction), 2));
}

bool Gimbal::sendMoving(std::string_view id, std::string_view data) {
    bool sent = false;
    {
        std::lock_guard<std::mutex> lock(motionMutex_);
        ++motionEpoch_;
        ++steerEpoch_;
        rateActive_ = true;
        sent = sendWrite('G', id, data);
    }
    motionChanged_.notify_all();
    return sent;
}

std::vector<std::string> Gimbal::gotoPackets(std::optional<double> yaw, std::optional<double> pitch,
                                             std::optional<double> roll,
                                             const MoveOptions& options) const {
    requireRange(options.speed, 1, 99, "speed");
    if (!yaw && !pitch && !roll) {
        throw std::invalid_argument("goto needs at least one angle");
    }
    const Limits& limits = options_.limits;
    checkAxis(yaw, limits.yawMin, limits.yawMax, "yaw", options.force);
    checkAxis(pitch, limits.pitchMin, limits.pitchMax, "pitch", options.force);

    const std::string prefix = options.mode == AngleMode::Encoder ? "GA" : "GI";
    const std::string speed = toHex(static_cast<std::uint32_t>(options.speed), 2);
    const auto packet = [&](char axis, const std::string& data) {
        return buildFrame(options_.source, 'G', 'w', prefix + axis, data);
    };
    if (yaw && pitch && !roll) {
        return {packet('M', encodeAngle(*yaw) + speed + encodeAngle(*pitch) + speed)};
    }
    std::vector<std::string> packets;
    if (yaw) {
        packets.push_back(packet('Y', encodeAngle(*yaw) + speed));
    }
    if (pitch) {
        packets.push_back(packet('P', encodeAngle(*pitch) + speed));
    }
    if (roll) {
        packets.push_back(packet('R', encodeAngle(*roll) + speed));
    }
    return packets;
}

bool Gimbal::goTo(std::optional<double> yaw, std::optional<double> pitch, std::optional<double> roll,
                  MoveOptions options) {
    // Dựng hết gói trước: một góc sai thì không trục nào được di chuyển.
    const auto packets = gotoPackets(yaw, pitch, roll, options);
    bool sent = true;
    {
        std::lock_guard<std::mutex> lock(motionMutex_);
        ++motionEpoch_;
        ++steerEpoch_;
        for (const auto& packet : packets) {
            sent = sendPacket(packet) && sent;
        }
    }
    motionChanged_.notify_all();
    return sent;
}

}  // namespace topotek
