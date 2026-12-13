#include "topotek/codec.h"

#include "hex.h"
#include "number.h"

namespace topotek {

std::string encodeAngle(double deg) {
    const std::int64_t value = scaledInteger(deg, 100.0, -32768, 32767, "angle");
    return toHex(static_cast<std::uint32_t>(value) & 0xFFFF, 4);
}

std::string encodeS8(int value, int limit) {
    requireRange(value, -limit, limit, "value");
    return toHex(static_cast<std::uint32_t>(value) & 0xFF, 2);
}

std::optional<int> decodeS16(std::string_view fourHex) {
    if (fourHex.size() != 4) {
        return std::nullopt;
    }
    const auto raw = parseHex(fourHex);
    if (!raw) {
        return std::nullopt;
    }
    const int value = static_cast<int>(*raw);
    return value >= 32768 ? value - 65536 : value;
}

std::optional<Attitude> decodeAttitude(std::string_view data) {
    if (data.size() < 12) {
        return std::nullopt;
    }
    const auto yaw = decodeS16(data.substr(0, 4));
    const auto pitch = decodeS16(data.substr(4, 4));
    const auto roll = decodeS16(data.substr(8, 4));
    if (!yaw || !pitch || !roll) {
        return std::nullopt;
    }
    return Attitude{*yaw / 100.0, *pitch / 100.0, *roll / 100.0};
}

std::optional<Thermal> decodeThermal(std::string_view data) {
    if (data.size() < 22) {
        return std::nullopt;
    }
    bool valid = true;
    const auto field = [&](std::size_t offset, std::size_t length) {
        const auto value = parseHex(data.substr(offset, length));
        valid = valid && value.has_value();
        return static_cast<int>(value.value_or(0));
    };
    Thermal t;
    t.maxX = field(0, 3);
    t.maxY = field(3, 2);
    t.maxC = field(5, 4) / 10.0;
    t.minX = field(9, 3);
    t.minY = field(12, 2);
    t.minC = field(14, 4) / 10.0;
    t.centerC = field(18, 4) / 10.0;
    if (!valid) {
        return std::nullopt;
    }
    return t;
}

std::optional<AttitudeSample> attitudeFromFrame(const Frame& frame) {
    AttitudeSample sample;
    if (frame.id == "GIA" || frame.id == "GIC") {
        sample.mode = AngleMode::Gyro;
    } else if (frame.id == "GAC" || frame.id == "GAA") {
        // GAA là lệnh bật luồng encoder; ID của gói tự phát chưa kiểm trên máy nên nhận cả hai.
        sample.mode = AngleMode::Encoder;
    } else {
        return std::nullopt;
    }
    const auto attitude = decodeAttitude(frame.data);
    if (!attitude) {
        return std::nullopt;
    }
    sample.attitude = *attitude;
    return sample;
}

}  // namespace topotek
