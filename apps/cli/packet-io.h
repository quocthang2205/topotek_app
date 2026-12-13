// Gói thô: transport cho --dry-run và nhật ký của -v / --log.
#pragma once

#include <atomic>
#include <fstream>
#include <memory>
#include <string>

#include "topotek/transport.h"
#include "topotek/types.h"

namespace cli {

// In gói thay vì gửi. Không mở socket nào và không bao giờ bịa phản hồi.
class DryRunTransport : public topotek::Transport {
public:
    explicit DryRunTransport(bool json) : json_(json) {}
    bool send(std::string_view bytes) override;
    std::optional<std::string> receive(topotek::Millis timeout) override;

private:
    const bool json_;
};

class PacketLog {
public:
    PacketLog(bool verbose, bool dryRun) : verbose_(verbose), dryRun_(dryRun) {}
    bool open(const std::string& path);  // ghi nối đuôi
    bool active() const { return verbose_ || file_.is_open(); }
    void write(const topotek::RawPacket& packet);  // chạy trên luồng ghi log của Gimbal
    bool failed() const { return failed_; }

private:
    const bool verbose_;
    const bool dryRun_;
    std::ofstream file_;
    std::atomic<bool> failed_{false};
};

}  // namespace cli
