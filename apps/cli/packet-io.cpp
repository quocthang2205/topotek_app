#include "packet-io.h"

#include <cstdio>
#include <ctime>
#include <iostream>
#include <thread>

#include "output.h"

namespace cli {
namespace {

// ISO 8601 UTC đến mili giây, để đối chiếu với log của thiết bị khác.
std::string timestamp(std::chrono::system_clock::time_point at) {
    const std::time_t seconds = std::chrono::system_clock::to_time_t(at);
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(at.time_since_epoch());
    std::tm time{};
    gmtime_r(&seconds, &time);
    char date[32];
    std::strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%S", &time);
    char out[48];
    std::snprintf(out, sizeof(out), "%s.%03dZ", date, static_cast<int>(millis.count() % 1000));
    return out;
}

}  // namespace

bool DryRunTransport::send(std::string_view bytes) {
    const std::string line = json_ ? "{\"tx\": " + jsonQuote(printablePacket(bytes)) +
                                         ", \"hex\": " + jsonQuote(hexBytes(bytes)) + "}\n"
                                   : printablePacket(bytes) + "\n";
    std::cout << line << std::flush;
    return true;
}

std::optional<std::string> DryRunTransport::receive(topotek::Millis timeout) {
    std::this_thread::sleep_for(timeout);
    return std::nullopt;
}

bool PacketLog::open(const std::string& path) {
    file_.open(path, std::ios::app);
    return file_.is_open();
}

void PacketLog::write(const topotek::RawPacket& packet) {
    const std::string line = std::string(packet.outgoing ? "-> " : "<- ") +
                             printablePacket(packet.bytes);
    if (verbose_) {
        std::cerr << line + "\n";
    }
    if (file_.is_open()) {
        // Đánh dấu dry-run để log không bị đọc nhầm là đã gửi.
        file_ << timestamp(packet.at) << (dryRun_ ? " dry-run " : " ") << line << std::endl;
        if (!file_.good()) {
            failed_ = true;
        }
    }
}

}  // namespace cli
