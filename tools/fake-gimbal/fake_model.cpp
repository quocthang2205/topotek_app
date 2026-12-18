#include "fake_model.h"

#include <cstdio>
#include <map>

namespace topotek::fake {
namespace {

std::string hex8(std::uint32_t value) {
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%08X", value);
    return buffer;
}

// Gói trả lời đảo địa chỉ nguồn và đích của yêu cầu.
std::string answer(const Frame& request, char rw, const std::string& id, const std::string& data) {
    return buildFrame(request.dst, request.src, rw, id, data);
}

}  // namespace

std::string Model::attitudeData() const {
    return encodeAngle(attitude_.yaw) + encodeAngle(attitude_.pitch) + encodeAngle(attitude_.roll);
}

std::string Model::queryData(const Frame& request) const {
    if (request.id == "GIC" || request.id == "GAC") {
        return attitudeData();
    }
    if (request.id == "SDC") {
        if (options_.noCard) {
            return "NNNNN";
        }
        return request.data == "01" ? "0E800" : "01000";
    }
    if (request.id == "TRC") {
        return tracking_;
    }
    if (request.id == "GIA") {
        return gyroStream_ ? "01" : "00";
    }
    if (request.id == "GAA") {
        return encoderStream_ ? "01" : "00";
    }
    static const std::map<std::string, std::string> fixed = {
        {"ZOM", "FF0F"}, {"FOC", "0032"}, {"ZMP", "142"}, {"VSN", "123"},  {"VER", "FAKE01"},
        {"ROT", "00"},   {"VID", "11"},   {"BIT", "K0"},  {"PIP", "00"},   {"IMG", "00"},
        {"DZM", "0A14"}, {"DFG", "000"},  {"MUL", "0010"}, {"GMS", "01"}};
    if (request.id == "REC") {
        return recording_ ? "01" : "00";
    }
    const auto found = fixed.find(request.id);
    return found == fixed.end() ? std::string() : found->second;
}

std::vector<std::string> Model::handle(const Frame& request) {
    if (request.rw == 'r') {
        // Im hẳn chứ không trả lỗi, để bên hỏi phải chờ hết giờ như khi mất liên lạc thật.
        if (request.id == "GIC" && options_.angleReplies >= 0 && ++angleQueries_ > options_.angleReplies) {
            return {};
        }
        if (request.id == "TMP") {
            return {buildFrame(request.dst, request.src, kNoRw, "TMP", "00000000002530")};
        }
        const std::string data = queryData(request);
        if (data.empty()) {
            return {answer(request, 'w', "ERE", "!!")};
        }
        // Máy thật trả ID GIA cho câu hỏi GIC.
        return {answer(request, 'r', request.id == "GIC" ? "GIA" : request.id, data)};
    }
    std::vector<std::string> replies{answer(request, request.rw, request.id, request.data)};
    applyWrite(request, replies);
    return replies;
}

void Model::move(double& axis, const std::string& data, std::size_t offset) {
    if (options_.frozen || data.size() < offset + 4) {
        return;
    }
    if (const auto value = decodeS16(std::string_view(data).substr(offset, 4))) {
        axis = *value / 100.0 * (1.0 - options_.shortfall);
    }
}

void Model::applyWrite(const Frame& request, std::vector<std::string>& replies) {
    const std::string& id = request.id;
    const std::string& data = request.data;
    if (id == "GIM" || id == "GAM") {
        move(attitude_.yaw, data, 0);
        move(attitude_.pitch, data, 6);
    } else if (id == "GIY" || id == "GAY") {
        move(attitude_.yaw, data, 0);
    } else if (id == "GIP" || id == "GAP") {
        move(attitude_.pitch, data, 0);
    } else if (id == "GIR" || id == "GAR") {
        move(attitude_.roll, data, 0);
    } else if (id == "GSM" && data.size() == 4) {
        const auto speed = [&](std::size_t at) {
            return static_cast<std::int8_t>(std::stoi(data.substr(at, 2), nullptr, 16));
        };
        attitude_.yaw += speed(0) * options_.rateSeconds;
        attitude_.pitch += speed(2) * options_.rateSeconds;
    } else if (id == "PTZ" && data == "05" && !options_.frozen) {
        attitude_ = {};
    } else if (id == "GIA") {
        gyroStream_ = data == "01";
    } else if (id == "GAA") {
        encoderStream_ = data == "01";
    } else if (id == "TRC") {
        tracking_ = data == "02" ? "01" : data;
    } else if (id == "LOC" && data.size() == 10 && tracking_ == "01") {
        tracking_ = "02";
    } else if (id == "REC") {
        recording_ = data == "0A" ? !recording_ : data == "01";
        if (!options_.noRecordFeedback) {
            replies.push_back(answer(request, 'w', id, (recording_ ? "11" : "00") + hex8(++fileCounter_)));
        }
    } else if (id == "CAP") {
        replies.push_back(answer(request, 'w', id, (data == "00" ? "00" : "11") + hex8(++fileCounter_)));
    } else if (id == "LRF") {
        const bool measuring = data == "02" || data == "03";
        replies.push_back(answer(request, 'w', "LRF", measuring ? "00123.4" : "00000.0"));
        replies.push_back(answer(request, 'w', "LON", measuring ? "E11312.3456" : "E00000.0000"));
        replies.push_back(answer(request, 'w', "LAT", measuring ? "N2230.1234" : "N0000.0000"));
    }
}

std::vector<std::string> Model::streamPackets() const {
    std::vector<std::string> packets;
    if (gyroStream_) {
        packets.push_back(buildFrame('G', 'P', 'r', "GIA", attitudeData()));
    }
    if (encoderStream_) {
        packets.push_back(buildFrame('G', 'P', 'r', "GAC", attitudeData()));
    }
    return packets;
}

std::string Model::thermalPacket() const {
    return buildFrame('D', 'P', kNoRw, "TMP", "13C7500FC004BE00E700F2");
}

}  // namespace topotek::fake
