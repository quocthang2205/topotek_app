// Ctrl+C / SIGTERM khi đang chuyển động, tham số sai, không có phản hồi.
#include <fcntl.h>

#include "cli_runner.h"
#include "test_support.h"

namespace {

using test::CliProcess;
using test::CliRig;
using std::chrono::seconds;

struct Motion {
    std::vector<std::string> args;
    const char* startId;
    const char* stopId;
    const char* stopData;
};

// Chạy lệnh, đợi chuyển động bắt đầu rồi bắn tín hiệu: phải gửi dừng và thoát với 128+N.
void checkInterrupt(const Motion& motion, int number, topotek::fake::Options options = {}) {
    CliRig rig(options);
    CliProcess process(rig.args(motion.args), rig.fake.port());
    const std::string name = motion.args[0] + " signal " + std::to_string(number);
    if (!rig.waitFor(motion.startId)) {
        test::fail(__FILE__, __LINE__, name + ": motion never started");
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    process.signal(number);
    const auto result = process.wait(seconds(6));
    if (result.code != 128 + number) {
        test::fail(__FILE__, __LINE__, name + ": exit " + std::to_string(result.code) + " " + result.err);
    }
    if (!rig.waitFor(motion.stopId, motion.stopData)) {
        test::fail(__FILE__, __LINE__, name + ": no stop " + motion.stopId + " " + motion.stopData);
    }
}

TEST_CASE(everyTerminationSignalStopsRate) {
    for (const int number : {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGTSTP}) {
        checkInterrupt({{"rate", "20", "0", "30"}, "GSM", "PTZ", "00"}, number);
    }
}

TEST_CASE(interruptStopsEveryContinuousMotion) {
    checkInterrupt({{"zoom", "in", "30"}, "ZMC", "ZMC", "00"}, SIGINT);
    checkInterrupt({{"focus", "far", "30"}, "FCC", "FCC", "00"}, SIGINT);
    checkInterrupt({{"aperture", "more", "30"}, "APC", "APC", "00"}, SIGTERM);
    checkInterrupt({{"dzoom", "1", "hold-up", "30"}, "DZM", "DZM", "10E"}, SIGINT);
    checkInterrupt({{"watch", "30"}, "GIA", "GIA", "00"}, SIGINT);
    checkInterrupt({{"watch", "30"}, "GAA", "GAA", "00"}, SIGTERM);
}

TEST_CASE(interruptStopsLaserEvenDuringALongWait) {
    checkInterrupt({{"lrf", "cont", "--wait", "30"}, "LRF", "LRF", "00"}, SIGINT);
}

TEST_CASE(interruptCancelsGotoWaitAndBench) {
    topotek::fake::Options frozen;
    frozen.model.frozen = true;
    checkInterrupt({{"goto", "50", "0", "--wait"}, "GIM", "PTZ", "00"}, SIGINT, frozen);
    // bench bị ngắt trong lúc về home: không được đi tiếp tới đích đầu tiên.
    CliRig rig;
    CliProcess process(rig.args({"bench"}), rig.fake.port());
    CHECK(rig.waitFor("PTZ", "05"));
    process.signal(SIGINT);
    CHECK_EQ(process.wait(seconds(6)).code, 130);
    CHECK(rig.waitFor("PTZ", "00"));
    CHECK_EQ(rig.count("GIM"), 0);
    CHECK_EQ(rig.count("PTZ", "05"), 1);
}

TEST_CASE(closedStdoutStillStopsTheStream) {
    CliRig rig;
    int ends[2];
    CHECK(::pipe2(ends, O_CLOEXEC) == 0);
    ::close(ends[0]);  // đầu đọc đóng, như "watch | head"
    CliProcess process(rig.args({"watch", "30"}), rig.fake.port(), ends[1]);
    ::close(ends[1]);
    const auto result = process.wait(seconds(6));
    CHECK(result.code >= 0);
    CHECK(rig.waitFor("GIA", "00"));
    CHECK(rig.waitFor("GAA", "00"));
}

TEST_CASE(badArgumentsExitTwoAndSendNothing) {
    CliRig rig;
    const std::vector<std::vector<std::string>> cases = {
        {}, {"fly"}, {"goto", "10"}, {"goto", "10", "x"}, {"goto", "nan", "0"}, {"goto", "500", "0"},
        {"goto", "0", "0", "--speed", "0"}, {"goto", "0", "0", "--mode", "up"},
        {"goto", "0", "0", "--wait", "--tol", "0"}, {"stop", "now"}, {"stop", "--wait"},
        {"rate", "100", "0"}, {"rate", "10", "0", "-1"}, {"zoom", "in", "inf"}, {"zoom", "up"},
        {"motor", "1"}, {"calibrate"}, {"pip", "7"}, {"palette", "0C"}, {"snap", "4"},
        {"rotate", "90"}, {"res", "3", "0"}, {"bitrate", "10"}, {"bitrate", "9", "--mbps"},
        {"bench", "--tol", "0"}, {"bench", "--fine-speed", "100"},
        {"dzoom", "0"}, {"dzoom", "0", "up", "2"}, {"fog", "auto", "256"}, {"read", "X", "ROT"},
        {"read", "D", "RO"}, {"zfp", "99999"}, {"tpoint", "1000", "0"}, {"trange", "3"},
        {"gps", "0", "200", "0", "0"}, {"lrf", "--wait"}, {"bench", "--n", "0"}, {"ymode", "x"},
        {"--port", "0", "stop"}, {"--ip", "not-an-ip-but-unused", "--dry-run", "--port", "x", "stop"}};
    for (const auto& args : cases) {
        const auto result = rig.run(args);
        if (result.code != 2) {
            std::string joined;
            for (const auto& arg : args) {
                joined += arg + " ";
            }
            test::fail(__FILE__, __LINE__, joined + "-> exit " + std::to_string(result.code));
        }
    }
    CHECK_EQ(rig.fake.received().size(), std::size_t{0});
}

TEST_CASE(forceBypassesTheAngleLimits) {
    CliRig rig;
    CHECK_EQ(rig.run({"--force", "yaw", "300"}).code, 0);
    CHECK(rig.waitFor("GIY"));
}

TEST_CASE(silentDeviceGivesNonZeroExit) {
    CliRig rig;
    test::BoundPort mute;
    const std::vector<std::vector<std::string>> cases = {
        {"attitude"}, {"read", "D", "ROT"}, {"zoompos"}, {"rotate", "180"}, {"snap"},
        {"temps"}, {"lrf", "--wait", "0.2"}, {"watch", "0.2"}, {"sd"}};
    for (const auto& command : cases) {
        auto args = rig.args(command);
        args[3] = std::to_string(mute.port());  // giá trị của --port
        CliProcess process(args, mute.port());
        const auto result = process.wait();
        if (result.code != 1) {
            test::fail(__FILE__, __LINE__, command[0] + " -> exit " + std::to_string(result.code));
        }
    }
}

TEST_CASE(errorReplyGivesNonZeroExit) {
    CliRig rig;
    const auto result = rig.run({"read", "D", "XYZ"});
    CHECK_EQ(result.code, 1);
    CHECK(result.err.find("ERE") != std::string::npos);
}

TEST_CASE(busyLocalPortIsReported) {
    CliRig rig;
    test::BoundPort busy;
    auto args = rig.args({"stop"});
    args[5] = std::to_string(busy.port());
    CliProcess process(args, rig.fake.port());
    const auto result = process.wait();
    CHECK_EQ(result.code, 1);
    CHECK(result.err.find("already in use") != std::string::npos);
}

}  // namespace
