// Dữ liệu định vị: nhị phân little-endian (GPS, UAV) và văn bản (LON, LAT, ALT, AZI).
#include <algorithm>
#include <charconv>
#include <cmath>
#include <stdexcept>

#include "number.h"
#include "topotek/codec.h"

namespace topotek {
namespace {

void appendLittleEndian(std::string& out, std::int64_t value, int bytes) {
    auto bits = static_cast<std::uint64_t>(value);
    for (int i = 0; i < bytes; ++i, bits >>= 8) {
        out += static_cast<char>(bits & 0xFF);
    }
}

void appendScaled(std::string& out, double value, double scale, int bytes, bool isSigned,
                  const char* name) {
    const int bitCount = bytes * 8;
    const std::int64_t low = isSigned ? -(std::int64_t{1} << (bitCount - 1)) : 0;
    const std::int64_t high = (std::int64_t{1} << (isSigned ? bitCount - 1 : bitCount)) - 1;
    appendLittleEndian(out, scaledInteger(value, scale, low, high, name), bytes);
}

void requireDegrees(double value, double limit, const char* name) {
    if (!std::isfinite(value) || value < -limit || value > limit) {
        throw std::invalid_argument(std::string(name) + " out of range");
    }
}

std::string degreesMinutes(double value, int degreeDigits, char positive, char negative) {
    const double absolute = std::fabs(value);
    int degrees = static_cast<int>(absolute);
    std::string minutes = formatFixed((absolute - degrees) * 60.0, 4, 7);
    // Làm tròn có thể ra 60.0000 phút: nhớ sang độ để chuỗi vẫn hợp lệ kiểu NMEA.
    if (minutes == "60.0000") {
        ++degrees;
        minutes = "00.0000";
    }
    std::string deg = std::to_string(degrees);
    deg.insert(0, static_cast<std::size_t>(degreeDigits) - std::min<std::size_t>(deg.size(), degreeDigits), '0');
    return std::string(1, value >= 0 ? positive : negative) + deg + minutes;
}

}  // namespace

std::string encodeGps(const GpsFix& fix) {
    requireDegrees(fix.lonDeg, 180.0, "longitude");
    requireDegrees(fix.latDeg, 90.0, "latitude");
    std::string out;
    appendScaled(out, fix.headingDeg, 100.0, 2, true, "heading");
    appendScaled(out, fix.lonDeg, 1e7, 4, true, "longitude");
    appendScaled(out, fix.latDeg, 1e7, 4, true, "latitude");
    appendScaled(out, fix.altM, 1000.0, 4, true, "altitude");
    return out;
}

std::string encodeUav(const UavState& uav) {
    std::string out;
    appendScaled(out, uav.yawDeg, 100.0, 2, true, "yaw");
    appendScaled(out, uav.pitchDeg, 100.0, 2, true, "pitch");
    appendScaled(out, uav.rollDeg, 100.0, 2, true, "roll");
    appendScaled(out, uav.speedMps, 100.0, 2, false, "speed");
    appendScaled(out, uav.trackDeg, 100.0, 2, false, "track");
    return out;
}

std::string formatFixed(double value, int decimals, int minWidth) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("value is not finite");
    }
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value,
                                      std::chars_format::fixed, decimals);
    if (result.ec != std::errc()) {
        throw std::invalid_argument("value too large to format");
    }
    std::string text(buffer, result.ptr);
    if (static_cast<int>(text.size()) < minWidth) {
        const std::size_t signLength = text[0] == '-' ? 1 : 0;  // đệm 0 sau dấu, giống printf
        text.insert(signLength, static_cast<std::size_t>(minWidth) - text.size(), '0');
    }
    return text;
}

std::string formatLongitude(double deg) {
    requireDegrees(deg, 180.0, "longitude");
    return degreesMinutes(deg, 3, 'E', 'W');
}

std::string formatLatitude(double deg) {
    requireDegrees(deg, 90.0, "latitude");
    return degreesMinutes(deg, 2, 'N', 'S');
}

}  // namespace topotek
