// topotek-cli: điều khiển gimbal Topotek từ terminal. Tên lệnh và tham số theo kht30b.py.
#include <csignal>
#include <iostream>
#include <stdexcept>

#include "connection.h"
#include "context.h"
#include "packet-io.h"

namespace {

using namespace cli;

constexpr double kReplyLingerSeconds = 0.2;
constexpr topotek::Millis kLogFlushSlice{100};

std::vector<Command> allCommands() {
    std::vector<Command> all;
    for (const auto group : {motionCommands, attitudeCommands, lensCommands, imageCommands,
                             sensorCommands, systemCommands}) {
        const auto commands = group();
        all.insert(all.end(), commands.begin(), commands.end());
    }
    return all;
}

Command findCommand(const std::string& name) {
    for (const auto& command : allCommands()) {
        if (command.name == name) {
            return command;
        }
    }
    throw std::invalid_argument("unknown command: " + name);
}

std::vector<OptionSpec> commandOptions(const std::string& name) {
    return findCommand(name).options;
}

void printHelp() {
    std::cout << "usage: topotek-cli [--ip A] [--port N] [--local-port N] [--dry-run] [--json]\n"
                 "                   [-v] [--force] [--log FILE] <command> [arguments]\n"
                 "       topotek-cli --serial DEV [...] <command> [arguments]  (UART 115200 8N1)\n"
                 "environment: KHT_IP (192.168.144.108), KHT_PORT (9003)\n"
                 "exit code: 0 ok, 1 not sent or no reply, 2 bad arguments, 128+N signal\n\n";
    for (const auto& command : allCommands()) {
        std::cout << "  " << command.name << " " << command.usage << "\n";
    }
}

int runOnDevice(const Command& command, const Args& args) {
    const bool dryRun = args.flag("--dry-run");
    const bool json = args.flag("--json");
    const Link link = parseLink(args);  // kiểm cả khi dry-run

    PacketLog log(args.flag("--verbose"), dryRun);
    if (const auto path = args.option("--log"); path && !log.open(*path)) {
        std::cerr << "error: cannot open log file: " << *path << "\n";
        return kUsage;
    }
    std::unique_ptr<topotek::Transport> transport;
    if (dryRun) {
        transport = std::make_unique<DryRunTransport>(json);
    } else {
        std::string error;
        transport = openTransport(link, error);
        if (!transport) {
            std::cerr << "error: " << error << "\n";
            return kFailed;
        }
    }

    topotek::GimbalOptions options;
    options.source = link.source();
    topotek::Gimbal gimbal(std::move(transport), options);
    if (log.active()) {
        gimbal.setPacketLogger([&log](const topotek::RawPacket& packet) { log.write(packet); });
    }
    int code = kOk;
    int interrupted = 0;
    {
        Interrupt interrupt(gimbal);
        const Context context{args, gimbal, interrupt, json, dryRun, args.flag("--force")};
        code = command.run(context);
        if (log.active() && !dryRun) {
            interrupt.sleepFor(kReplyLingerSeconds);  // để log kịp ghi phản hồi của lệnh ghi
        }
        // Đợi log ghi xong khi luồng tín hiệu còn sống: log kẹt thì Ctrl+C vẫn kết thúc được.
        const auto flushLog = [&gimbal] {
            while (!gimbal.flushPacketLog(kLogFlushSlice)) {
            }
        };
        flushLog();
        interrupted = interrupt.signalNumber();  // đọc sau khi đợi: tín hiệu có thể tới trong lúc đó
        if (interrupted != 0) {
            interrupt.stopAll();  // lệnh chuyển động có thể đã gửi sau lần dừng của luồng tín hiệu
            flushLog();
        }
    }
    const topotek::Stats stats = gimbal.stats();
    if (log.failed()) {
        std::cerr << "warning: writing the log file failed\n";
    }
    if (stats.logDropped > 0) {
        std::cerr << "warning: " << stats.logDropped << " packet(s) are missing from the log\n";
    }
    if (dryRun && code == kFailed) {
        code = kOk;  // không có thiết bị thì lệnh đọc luôn "không trả lời"
    }
    if (stats.sendFailures > 0) {
        std::cerr << "error: " << stats.sendFailures << " packet(s) could not be sent\n";
        code = kFailed;
    }
    if (stats.errorReplies > 0 && std::string(command.name) != "info") {
        std::cerr << "error: the gimbal replied ERE (command rejected)\n";
        code = kFailed;
    }
    return interrupted != 0 ? 128 + interrupted : code;
}

int run(const std::vector<std::string>& tokens) {
    const Args args = parseArguments(tokens, commandOptions);
    if (args.flag("--help")) {
        printHelp();
        return kOk;
    }
    if (args.command.empty()) {
        printHelp();
        return kUsage;
    }
    const Command command = findCommand(args.command);
    if (args.positional.size() < command.minArgs || args.positional.size() > command.maxArgs) {
        throw std::invalid_argument("usage: " + args.command + " " + command.usage);
    }
    if (command.needsDevice) {
        return runOnDevice(command, args);
    }
    // selftest: transport dry-run chỉ để có đủ Context, không lệnh nào được gửi.
    topotek::Gimbal gimbal(std::make_unique<DryRunTransport>(false));
    Interrupt interrupt(gimbal);
    return command.run({args, gimbal, interrupt, args.flag("--json"), true, false});
}

}  // namespace

int main(int argc, char** argv) {
    Interrupt::blockSignals();
    // SIGPIPE mặc định giết tiến trình mà không dừng gimbal (ví dụ: bench | head).
    std::signal(SIGPIPE, SIG_IGN);
    try {
        return run(std::vector<std::string>(argv + 1, argv + argc));
    } catch (const std::invalid_argument& error) {
        std::cerr << "error: " << error.what() << "\n";
        return kUsage;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << "\n";
        return kFailed;
    }
}
