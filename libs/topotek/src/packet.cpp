#include "topotek/packet.h"

#include <stdexcept>

#include "hex.h"

namespace topotek {
namespace {

constexpr std::size_t kIdLength = 3;
constexpr std::size_t kCrcLength = 2;

// Số ký tự của trường độ dài, theo 3 ký tự header; 0 nếu header lạ.
std::size_t lengthFieldSize(std::string_view head) {
    if (head == "#TP" || head == "#tp") {
        return 1;
    }
    if (head == "#tP") {
        return 2;
    }
    if (head == "#Tp") {
        return 4;
    }
    return 0;
}

}  // namespace

std::string checksum(std::string_view body) {
    unsigned sum = 0;
    for (const char c : body) {
        sum += static_cast<unsigned char>(c);
    }
    return toHex(sum & 0xFF, 2);
}

std::string buildFrame(char src, char dst, char rw, std::string_view id, std::string_view data) {
    if (id.size() != kIdLength) {
        throw std::invalid_argument("frame id must be 3 characters");
    }
    const std::size_t n = data.size();
    if (n > kMaxDataLength) {
        throw std::invalid_argument("frame data too long");
    }
    std::string head;
    int lengthDigits = 1;
    if (n <= 0xF) {
        head = (n == 2) ? "#TP" : "#tp";
    } else if (n <= 0xFF) {
        head = "#tP";
        lengthDigits = 2;
    } else {
        head = "#Tp";
        lengthDigits = 4;
    }
    std::string body = head;
    body += src;
    body += dst;
    body += toHex(static_cast<std::uint32_t>(n), lengthDigits);
    if (rw != kNoRw) {
        body += rw;
    }
    body += id;
    body += data;
    return body + checksum(body);
}

std::optional<std::size_t> frameSize(std::string_view bytes) {
    if (bytes.size() < 3) {
        return std::nullopt;
    }
    const std::size_t digits = lengthFieldSize(bytes.substr(0, 3));
    if (digits == 0) {
        return std::size_t{0};
    }
    // header(3) + src + dst + trường độ dài
    const std::size_t idStart = 5 + digits;
    if (bytes.size() < idStart + kIdLength) {
        return std::nullopt;
    }
    const auto length = parseHex(bytes.substr(5, digits));
    if (!length) {
        return std::size_t{0};
    }
    const std::size_t rwLength = bytes.substr(idStart, kIdLength) == "TMP" ? 0 : 1;
    return idStart + rwLength + kIdLength + *length + kCrcLength;
}

std::optional<Frame> parseFrame(std::string_view bytes) {
    const std::size_t start = bytes.find('#');
    if (start == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view packet = bytes.substr(start);
    const auto size = frameSize(packet);
    // Kiểm đủ byte trước khi cắt: trường độ dài là dữ liệu không tin cậy.
    if (!size || *size == 0 || packet.size() < *size) {
        return std::nullopt;
    }
    const std::size_t crcOffset = *size - kCrcLength;
    if (packet.substr(crcOffset, kCrcLength) != checksum(packet.substr(0, crcOffset))) {
        return std::nullopt;
    }

    Frame frame;
    frame.src = packet[3];
    frame.dst = packet[4];
    std::size_t idOffset = 5 + lengthFieldSize(packet.substr(0, 3));
    if (packet.substr(idOffset, kIdLength) == "TMP") {
        frame.rw = kNoRw;
    } else {
        frame.rw = packet[idOffset];
        idOffset += 1;
    }
    frame.id = std::string(packet.substr(idOffset, kIdLength));
    frame.data = std::string(packet.substr(idOffset + kIdLength, crcOffset - idOffset - kIdLength));
    return frame;
}

}  // namespace topotek
