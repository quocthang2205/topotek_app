// Dữ liệu định vị của máy bay và đồng bộ giờ (dst D).
#include <cmath>
#include <stdexcept>

#include "topotek/gimbal.h"

namespace topotek {
namespace {

std::string formatTime(const std::tm& time, const char* format) {
    char buffer[32];
    const std::size_t length = std::strftime(buffer, sizeof(buffer), format, &time);
    return std::string(buffer, length);
}

}  // namespace

bool Gimbal::feedGps(const GpsFix& fix) {
    return sendWrite('D', "GPS", encodeGps(fix));
}

bool Gimbal::feedUav(const UavState& uav) {
    return sendWrite('D', "UAV", encodeUav(uav));
}

bool Gimbal::feedGpsText(double lonDeg, double latDeg, double altM, double headingDeg) {
    // Định dạng và kiểm cả 4 giá trị trước khi gửi gói đầu tiên.
    double heading = std::fmod(headingDeg, 360.0);
    if (heading < 0) {
        heading += 360.0;
    }
    const std::string lon = formatLongitude(lonDeg);
    const std::string lat = formatLatitude(latDeg);
    const std::string alt = formatFixed(altM, 1, 0);
    const std::string azimuth = formatFixed(heading, 1, 5);
    if (alt.size() > 0xF) {
        throw std::invalid_argument("altitude out of range");
    }
    bool sent = sendWrite('D', "LON", lon);
    sent = sendWrite('D', "LAT", lat) && sent;
    sent = sendWrite('D', "ALT", alt) && sent;
    return sendWrite('D', "AZI", azimuth) && sent;
}

bool Gimbal::syncTimeUtc(std::time_t now) {
    std::tm time{};
    if (gmtime_r(&now, &time) == nullptr) {
        return false;
    }
    return sendWrite('D', "UTC", formatTime(time, "%H%M%S%d%m%y"));
}

bool Gimbal::syncTimeLocal(std::time_t now) {
    std::tm time{};
    if (localtime_r(&now, &time) == nullptr) {
        return false;
    }
    return sendWrite('D', "TIM", formatTime(time, "%Y%m%d%H%M%S"));
}

}  // namespace topotek
