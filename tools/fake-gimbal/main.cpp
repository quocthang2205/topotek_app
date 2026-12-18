// Gimbal giả để thử CLI/GUI không cần thiết bị. Chỉ nghe trên 127.0.0.1.
#include <charconv>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include "fake_gimbal.h"

namespace {

volatile std::sig_atomic_t interrupted = 0;

void onSignal(int) {
    interrupted = 1;
}

template <typename T>
bool parseNumber(const char* text, T low, T high, T& out) {
    const char* end = text + std::strlen(text);
    const auto result = std::from_chars(text, end, out);
    return result.ec == std::errc() && result.ptr == end && out >= low && out <= high;
}

constexpr const char* kUsage =
    "usage: fake-gimbal [--port N] [--shortfall 0..1] [--delay-ms N] [--drop-every N]\n"
    "                   [--no-duplicate] [--corrupt-crc] [--frozen] [--thermal]\n"
    "                   [--no-card] [--no-rec-feedback]\n";

bool parseArguments(int argc, char** argv, topotek::fake::Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        const char* value = i + 1 < argc ? argv[i + 1] : "";
        int number = 0;
        if (name == "--no-duplicate") {
            options.duplicate = false;
        } else if (name == "--corrupt-crc") {
            options.corruptCrc = true;
        } else if (name == "--frozen") {
            options.model.frozen = true;
        } else if (name == "--thermal") {
            options.thermalPush = true;
        } else if (name == "--no-card") {
            options.model.noCard = true;
        } else if (name == "--no-rec-feedback") {
            options.model.noRecordFeedback = true;
        } else if (name == "--port" && parseNumber(value, 0, 65535, number)) {
            options.port = static_cast<std::uint16_t>(number);
            ++i;
        } else if (name == "--delay-ms" && parseNumber(value, 0, 60000, number)) {
            options.delay = std::chrono::milliseconds(number);
            ++i;
        } else if (name == "--drop-every" && parseNumber(value, 0, 1000000, options.dropEvery)) {
            ++i;
        } else if (name == "--shortfall" && parseNumber(value, 0.0, 1.0, options.model.shortfall)) {
            ++i;
        } else {
            return false;
        }
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    topotek::fake::Options options;
    options.port = 9003;
    if (!parseArguments(argc, argv, options)) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    topotek::fake::FakeGimbal gimbal(options);
    std::string error;
    if (!gimbal.start(error)) {
        std::fprintf(stderr, "fake-gimbal: %s\n", error.c_str());
        return 1;
    }
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    std::printf("fake-gimbal on 127.0.0.1:%u (Ctrl+C to quit)\n", gimbal.port());
    std::fflush(stdout);
    while (!interrupted) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return 0;
}
