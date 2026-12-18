// Bám mục tiêu có sẵn trong gimbal: LOC chọn điểm, TRC đọc trạng thái và dừng (dst D).
// Nguồn: driver ArduPilot AP_Mount_Topotek. PDF 2020 chỉ có TRC, không mô tả LOC.
#include <cmath>
#include <cstdint>
#include <stdexcept>

#include "hex.h"
#include "number.h"
#include "topotek/gimbal.h"

namespace topotek {
namespace {

constexpr double kHalfSpan = 1000.0;  // LOC tính tâm từ -1000 tới 1000 trên mỗi trục, 0 là giữa hình
// Ô bám 60 px trên khung 1920x1080, đổi sang đơn vị của LOC như ArduPilot.
constexpr int kBoxWidth = 62;
constexpr int kBoxHeight = 111;
constexpr char kPointMode = 9;  // gimbal tự tìm vật quanh điểm chạm

void appendS16(std::string& data, int value) {
    const auto bits = static_cast<std::uint16_t>(value);
    data += static_cast<char>(bits >> 8);
    data += static_cast<char>(bits & 0xFF);
}

int centre(double position) {
    return static_cast<int>(std::lround((position * 2.0 - 1.0) * kHalfSpan));
}

}  // namespace

std::optional<TrackingState> Gimbal::trackingState(Millis timeout) {
    const auto reply = request('D', "TRC", "00", {"TRC"}, 2, timeout);
    const auto value = reply ? parseHex(std::string_view(reply->data).substr(0, 2)) : std::nullopt;
    if (!value || (*value > 2 && *value != 4)) {
        return std::nullopt;
    }
    return static_cast<TrackingState>(*value);
}

TrackResult Gimbal::trackPoint(double x, double y, std::optional<std::uint64_t> expectedEpoch) {
    if (!(x >= 0.0 && x <= 1.0 && y >= 0.0 && y <= 1.0)) {  // phủ định để NaN cũng bị từ chối
        throw std::invalid_argument("tracking point must be within 0..1");
    }
    const std::uint64_t epoch = expectedEpoch ? *expectedEpoch : motionEpoch();
    TrackResult result;
    result.before = trackingState();
    if (!result.before || *result.before == TrackingState::LensUnsupported) {
        return result;
    }
    std::string data;
    appendS16(data, centre(x));
    appendS16(data, centre(y));
    appendS16(data, kBoxWidth);
    appendS16(data, kBoxHeight);
    data += '\0';
    data += kPointMode;
    {
        std::lock_guard<std::mutex> lock(motionMutex_);
        // STOP bấm trong lúc chờ đọc trạng thái phải thắng.
        if (aborted_ || motionEpoch_ != epoch) {
            result.cancelled = true;
            return result;
        }
        ++motionEpoch_;
        ++steerEpoch_;
        trackingActive_ = true;  // đặt trước khi gửi: gói có thể đã tới dù hàm gửi báo lỗi
        if (*result.before == TrackingState::Stopped) {
            sendWrite('D', "TRC", "02");  // đang tắt hẳn thì phải bật chế độ chờ bám trước
        }
        result.sent = sendWrite('D', "LOC", data);
    }
    motionChanged_.notify_all();
    return result;
}

bool Gimbal::stopTracking() {
    bool sent = false;
    {
        std::lock_guard<std::mutex> lock(motionMutex_);
        ++motionEpoch_;
        ++steerEpoch_;
        // Gửi cả khi cờ đã tắt: gói dừng trước đó có thể đã rơi, hoặc phần mềm khác đã bật bám.
        sent = sendRepeated('D', "TRC", "01");
        trackingActive_ = trackingActive_ && !sent;
    }
    motionChanged_.notify_all();
    return sent;
}

}  // namespace topotek
