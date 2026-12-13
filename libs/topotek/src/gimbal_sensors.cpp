// Nhiệt độ (dst D) và laser đo xa (dst E).
#include "decimal.h"
#include "number.h"
#include "topotek/gimbal.h"

namespace topotek {
namespace {

std::string padded(int value, int high, std::size_t width, const char* name) {
    requireRange(value, 0, high, name);
    std::string text = std::to_string(value);
    text.insert(0, width - text.size(), '0');
    return text;
}

void collectLrf(const Frame& frame, LrfResult& result) {
    if (frame.id == "LRF") {
        if (!isLrfMeasurement(frame.data)) {
            return;
        }
        const auto distance = parseDecimal(frame.data);
        if (!distance) {
            result.status = "ERR";
        } else if (*distance > 0) {
            result.distanceM = *distance;
        } else if (result.status.empty()) {
            result.status = "0";
        }
        return;
    }
    if ((frame.id != "LON" && frame.id != "LAT") || !result.distanceM || frame.data.empty()) {
        return;
    }
    const auto coordinate = parseDecimal(std::string_view(frame.data).substr(1));
    if (coordinate && *coordinate != 0) {  // tọa độ 0 là gói phát lúc rảnh
        (frame.id == "LON" ? result.lon : result.lat) = frame.data;
    }
}

}  // namespace

bool Gimbal::temperatureRange(bool wide) {
    return sendWrite('D', "TMR", wide ? "01" : "00");
}

std::optional<Thermal> Gimbal::temperatures(Millis wait) {
    // Gimbal tự phát liên tục: nghe hết khoảng chờ và lấy mẫu cuối, không gửi gì.
    std::optional<Thermal> latest;
    exchange({}, wait, [&](const Frame& frame) {
        if (frame.id == "TMP") {
            if (const auto value = decodeThermal(frame.data)) {
                latest = value;
            }
        }
        return false;
    });
    return latest;
}

std::optional<std::string> Gimbal::temperatureRegion(int x, int y, int w, int h, Millis wait) {
    const std::string data = padded(x, 999, 3, "x") + padded(y, 999, 3, "y") +
                             padded(w, 99, 2, "w") + padded(h, 99, 2, "h");
    const std::string packet = buildFrame(options_.source, 'D', 'r', "TMP", data);
    std::optional<std::string> reply;
    exchange([&] { return sendPacket(packet); }, wait, [&](const Frame& frame) {
        // Phân biệt với gói TMP tự phát (22 ký tự) bằng độ dài.
        if (frame.id == "TMP" && frame.data.size() == 14) {
            reply = frame.data;
        }
        return reply.has_value();
    });
    return reply;
}

LrfResult Gimbal::lrf(LrfMode mode, Millis wait) {
    const std::string data = "0" + std::to_string(static_cast<int>(mode));
    LrfResult result;
    const auto send = [&] {
        // Enable được coi như laser đang phát (chưa đo trên máy) nên cũng phải được tắt khi dừng.
        if (mode == LrfMode::Single) {
            result.sent = sendWrite('E', "LRF", data);
        } else {
            result.sent = sendContinuous(lrfActive_, mode != LrfMode::Stop, 'E', "LRF", data);
        }
        return result.sent;
    };
    exchange(send, wait, [&](const Frame& frame) {
        collectLrf(frame, result);
        return false;
    });
    if (!result.distanceM) {
        result.status = result.status.empty() ? "no valid measurement"
                                              : "no valid measurement (" + result.status + ")";
    } else {
        result.status.clear();
    }
    return result;
}

}  // namespace topotek
