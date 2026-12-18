// Lệnh ảnh và hệ thống (dst D): hiển thị, ghi hình, bộ mã hóa, thẻ nhớ.
#include <stdexcept>

#include "hex.h"
#include "number.h"
#include "topotek/gimbal.h"

namespace topotek {
namespace {

std::string code(int value) {
    return toHex(static_cast<std::uint32_t>(value), 2);
}

std::string digit(int value, int low, int high, const char* name) {
    requireRange(value, low, high, name);
    return std::to_string(value);
}

std::string padded(long long value, std::size_t width) {
    std::string text = std::to_string(value);
    text.insert(0, width > text.size() ? width - text.size() : 0, '0');
    return text;
}

// "11" + 8 hex số file.
std::optional<FileFeedback> parseFeedback(const std::string& data) {
    const auto fileId = parseHex(std::string_view(data).substr(2, 8));
    if (!fileId) {
        return std::nullopt;
    }
    return FileFeedback{data.compare(0, 2, "11") == 0, *fileId};
}

// Dung lượng MB ở 5 ký tự hex đầu; không có thẻ thì gimbal trả 'N'.
std::optional<int> parseMegabytes(const std::optional<Frame>& reply) {
    if (!reply) {
        return std::nullopt;
    }
    const auto value = parseHex(std::string_view(reply->data).substr(0, 5));
    return value ? std::optional<int>(static_cast<int>(*value)) : std::nullopt;
}

bool saysNoCard(const std::optional<Frame>& reply) {
    return reply && !reply->data.empty() && reply->data.front() == 'N';
}

}  // namespace

bool Gimbal::pip(int mode) {
    if (mode != 0x0A) {
        requireRange(mode, 0, 3, "pip");
    }
    return sendWrite('D', "PIP", code(mode));
}

bool Gimbal::palette(int index) {
    requireRange(index, 0, 0x0B, "palette");
    return sendWrite('D', "IMG", code(index));
}

bool Gimbal::day() {
    return sendWrite('D', "IRC", "00");
}

bool Gimbal::night() {
    return sendWrite('D', "IRC", "01");
}

bool Gimbal::rotate(int degrees) {
    if (degrees != 0 && degrees != 180) {
        throw std::invalid_argument("rotation must be 0 or 180");
    }
    return sendWrite('D', "ROT", degrees == 0 ? "00" : "02");
}

bool Gimbal::resolution(int target, int res) {
    return sendWrite('D', "VID", digit(target, 0, 2, "target") + digit(res, 0, 3, "resolution"));
}

bool Gimbal::codec(int stream, bool h265) {
    return sendWrite('D', "ENT", digit(stream, 0, 9, "stream") + (h265 ? "1" : "0"));
}

bool Gimbal::bitrateKbps(int kbps) {
    requireRange(kbps, 50, 99999, "bitrate kbps");
    return sendWrite('D', "BIT", "K" + padded(kbps, 5));
}

bool Gimbal::bitrateMbps(int mbps) {
    requireRange(mbps, 1, 8, "bitrate Mbps");
    return sendWrite('D', "BIT", "0" + std::to_string(mbps) + "0000");
}

std::optional<std::string> Gimbal::readBitrate() {
    return read('D', "BIT");
}

bool Gimbal::digitalZoom(int camera, double times) {
    const std::string cam = digit(camera, 0, 9, "camera");
    return sendWrite('D', "DZM", cam + "0F" + padded(scaledInteger(times, 10.0, 0, 999, "zoom"), 3));
}

bool Gimbal::digitalZoomStep(int camera, DzoomStep step) {
    const std::string data = digit(camera, 0, 9, "camera") + code(static_cast<int>(step));
    const auto index = static_cast<std::size_t>(camera);
    std::lock_guard<std::mutex> lock(motionMutex_);
    if (step == DzoomStep::Stop) {
        const bool sent = sendRepeated('D', "DZM", data);
        dzoomHeld_[index] = dzoomHeld_[index] && !sent;
        return sent;
    }
    if (step == DzoomStep::HoldUp || step == DzoomStep::HoldDown) {
        dzoomHeld_[index] = true;
        dzoomUsed_[index] = true;
    }
    return sendWrite('D', "DZM", data);
}

std::optional<DzoomInfo> Gimbal::readDigitalZoom() {
    const auto data = read('D', "DZM");
    if (!data) {
        return std::nullopt;
    }
    DzoomInfo info;
    info.raw = *data;
    if (data->size() >= 4) {
        const auto thermal = parseHex(std::string_view(*data).substr(0, 2));
        const auto visible = parseHex(std::string_view(*data).substr(2, 2));
        if (thermal && visible) {
            info.thermalX = *thermal / 10.0;
            info.visibleX = *visible / 10.0;
        }
    }
    return info;
}

bool Gimbal::fog(FogMode mode, int intensity) {
    requireRange(intensity, 0, 255, "intensity");
    return sendWrite('D', "DFG", std::to_string(static_cast<int>(mode)) + code(intensity));
}

bool Gimbal::iso(int level) {
    requireRange(level, 0, 5, "ISO");
    return sendWrite('D', "ISO", code(level));
}

std::optional<FileFeedback> Gimbal::record(RecordAction action, Millis wait) {
    std::optional<FileFeedback> feedback;
    exchange([&] { return sendWrite('D', "REC", code(static_cast<int>(action))); }, wait,
             [&](const Frame& frame) {
                 if (frame.id == "REC" && frame.data.size() >= 10) {
                     feedback = parseFeedback(frame.data);
                 }
                 return feedback.has_value();
             });
    return feedback;
}

std::optional<bool> Gimbal::recordingState(Millis timeout) {
    const auto reply = request('D', "REC", "00", {"REC"}, 2, timeout);
    if (!reply || reply->data.size() < 2 || reply->data[0] != '0' ||
        (reply->data[1] != '0' && reply->data[1] != '1')) {
        return std::nullopt;
    }
    return reply->data[1] == '1';
}

std::optional<FileFeedback> Gimbal::snap(SnapKind kind, Millis wait) {
    std::optional<FileFeedback> feedback;
    exchange([&] { return sendWrite('D', "CAP", code(static_cast<int>(kind))); }, wait,
             [&](const Frame& frame) {
                 if (frame.id == "CAP" && frame.data.size() >= 10) {
                     feedback = parseFeedback(frame.data);
                 }
                 return feedback.has_value();
             });
    return feedback;
}

SdInfo Gimbal::sdInfo(Millis timeout) {
    SdInfo info;
    const auto freeReply = request('D', "SDC", "00", {"SDC"}, 1, timeout);
    const auto totalReply = request('D', "SDC", "01", {"SDC"}, 1, timeout);
    if (freeReply || totalReply) {
        info.cardPresent = !(saysNoCard(freeReply) || saysNoCard(totalReply));
    }
    info.freeMb = parseMegabytes(freeReply);
    info.totalMb = parseMegabytes(totalReply);
    return info;
}

}  // namespace topotek
