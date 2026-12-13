// Mã hóa và giải mã phần data của gói. Thuần, không IO.
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "topotek/packet.h"

namespace topotek {

// Giới hạn của s16 đơn vị 0.01 độ.
constexpr double kMaxEncodableAngle = 327.67;
constexpr double kMinEncodableAngle = -327.68;

struct Attitude {
    double yaw = 0;
    double pitch = 0;
    double roll = 0;
};

struct Thermal {
    double maxC = 0;
    int maxX = 0;
    int maxY = 0;
    double minC = 0;
    int minX = 0;
    int minY = 0;
    double centerC = 0;
};

struct GpsFix {
    double headingDeg = 0;  // -327.68..327.67 (giới hạn của trường s16)
    double lonDeg = 0;
    double latDeg = 0;
    double altM = 0;
};

struct UavState {
    double yawDeg = 0;
    double pitchDeg = 0;  // + = xuống, theo thư viện Python
    double rollDeg = 0;
    double speedMps = 0;  // 0..655.35
    double trackDeg = 0;  // 0..655.35
};

enum class AngleMode { Gyro, Encoder };

struct AttitudeSample {
    AngleMode mode = AngleMode::Gyro;
    Attitude attitude;
};

// Các hàm encode ném std::invalid_argument khi giá trị ngoài dải hoặc không hữu hạn.
std::string encodeAngle(double deg);
std::string encodeS8(int value, int limit = 99);
std::string encodeGps(const GpsFix& fix);    // 14 byte little-endian
std::string encodeUav(const UavState& uav);  // 10 byte little-endian

// Các hàm decode trả nullopt khi dữ liệu thiếu hoặc không phải hex.
std::optional<int> decodeS16(std::string_view fourHex);
std::optional<Attitude> decodeAttitude(std::string_view data);  // >= 12 ký tự
std::optional<Thermal> decodeThermal(std::string_view data);    // >= 22 ký tự

// Góc từ gói GIA/GIC (gyro) hoặc GAC/GAA (encoder), kể cả gói tự phát.
std::optional<AttitudeSample> attitudeFromFrame(const Frame& frame);

// Định dạng văn bản không phụ thuộc locale (GUI đặt locale vi_VN vẫn dùng dấu chấm).
std::string formatFixed(double value, int decimals, int minWidth);
// Độ sang "H" + độ + phút, ví dụ E12012.1253 (LON) hoặc N3011.0246 (LAT).
std::string formatLongitude(double deg);
std::string formatLatitude(double deg);

}  // namespace topotek
