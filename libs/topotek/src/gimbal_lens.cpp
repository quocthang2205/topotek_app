// Lệnh ống kính (dst M).
#include <charconv>

#include "hex.h"
#include "number.h"
#include "topotek/gimbal.h"

namespace topotek {
namespace {

constexpr Millis kQueryTimeout{1500};

std::string code(int value) {
    return toHex(static_cast<std::uint32_t>(value), 2);
}

std::string zoomFocusField(const std::optional<int>& value, const char* name) {
    if (!value) {
        return "NNNN";
    }
    requireRange(*value, -32768, 32767, name);
    return toHex(static_cast<std::uint32_t>(*value) & 0xFFFF, 4);
}

}  // namespace

bool Gimbal::zoom(ZoomDir direction) {
    return sendContinuous(zoomActive_, direction != ZoomDir::Stop, 'M', "ZMC",
                          code(static_cast<int>(direction)));
}

bool Gimbal::focus(FocusAction action) {
    const std::string data = code(static_cast<int>(action));
    // Auto/manual là đổi chế độ, không phải chuyển động cần dừng.
    if (action == FocusAction::Auto || action == FocusAction::Manual) {
        return sendWrite('M', "FCC", data);
    }
    return sendContinuous(focusActive_, action != FocusAction::Stop, 'M', "FCC", data);
}

bool Gimbal::aperture(ApertureAction action) {
    return sendContinuous(apertureActive_, action != ApertureAction::Stop, 'M', "APC",
                          code(static_cast<int>(action)));
}

bool Gimbal::stopLens() {
    std::lock_guard<std::mutex> lock(motionMutex_);
    // Gửi cả khi cờ đã tắt: gói dừng trước đó có thể đã rơi trên đường truyền.
    const bool zoomStopped = sendRepeated('M', "ZMC", "00");
    const bool focusStopped = sendRepeated('M', "FCC", "00");
    const bool apertureStopped = sendRepeated('M', "APC", "00");
    zoomActive_ = zoomActive_ && !zoomStopped;
    focusActive_ = focusActive_ && !focusStopped;
    apertureActive_ = apertureActive_ && !apertureStopped;
    bool sent = zoomStopped && focusStopped && apertureStopped;
    for (std::size_t camera = 0; camera < dzoomUsed_.size(); ++camera) {
        if (!dzoomUsed_[camera]) {
            continue;
        }
        const bool stopped = sendRepeated('D', "DZM", std::to_string(camera) + "0E");
        dzoomHeld_[camera] = dzoomHeld_[camera] && !stopped;
        sent = sent && stopped;
    }
    return sent;
}

std::optional<int> Gimbal::zoomPosition() {
    const auto reply = request('M', "ZOM", "00", {"ZOM"}, 4, kQueryTimeout);
    return reply ? decodeS16(std::string_view(reply->data).substr(0, 4)) : std::nullopt;
}

std::optional<int> Gimbal::focusPosition() {
    const auto reply = request('M', "FOC", "00", {"FOC"}, 4, kQueryTimeout);
    return reply ? decodeS16(std::string_view(reply->data).substr(0, 4)) : std::nullopt;
}

bool Gimbal::setZoomFocus(std::optional<int> zoom, std::optional<int> focus) {
    return sendWrite('M', "ZFP", zoomFocusField(zoom, "zoom") + zoomFocusField(focus, "focus"));
}

std::optional<double> Gimbal::magnification() {
    const auto reply = request('M', "ZMP", "00", {"ZMP"}, 3, kQueryTimeout);
    if (!reply) {
        return std::nullopt;
    }
    // 3 chữ số thập phân, đơn vị 0.1x: "142" là 14.2x.
    int tenths = 0;
    const char* begin = reply->data.data();
    const auto parsed = std::from_chars(begin, begin + 3, tenths);
    if (parsed.ec != std::errc() || parsed.ptr != begin + 3) {
        return std::nullopt;
    }
    return tenths / 10.0;
}

bool Gimbal::setMagnification(double times) {
    std::string digits = std::to_string(scaledInteger(times, 10.0, 0, 9999, "magnification"));
    digits.insert(0, 4 - digits.size(), '0');
    return sendWrite('M', "MUL", digits);
}

}  // namespace topotek
