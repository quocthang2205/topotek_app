#include "topotek/stream_framer.h"

#include "topotek/packet.h"

namespace topotek {

void StreamFramer::push(std::string_view bytes) {
    if (bytes.size() > kMaxBuffered) {
        bytes.remove_prefix(bytes.size() - kMaxBuffered);
    }
    if (buffer_.size() + bytes.size() > kMaxBuffered) {
        buffer_.erase(0, buffer_.size() + bytes.size() - kMaxBuffered);
    }
    buffer_.append(bytes);
}

std::optional<std::string> StreamFramer::next() {
    while (true) {
        buffer_.erase(0, buffer_.find('#'));  // không có '#': bỏ hết
        const auto size = frameSize(buffer_);
        if (!size) {
            return std::nullopt;
        }
        if (*size == 0 || *size > kMaxFrame) {
            buffer_.erase(0, 1);
            continue;
        }
        if (buffer_.size() < *size) {
            return std::nullopt;
        }
        std::string packet = buffer_.substr(0, *size);
        buffer_.erase(0, parseFrame(packet) ? *size : 1);
        return packet;
    }
}

void StreamFramer::skipPartial() {
    buffer_.erase(0, 1);
}

}  // namespace topotek
