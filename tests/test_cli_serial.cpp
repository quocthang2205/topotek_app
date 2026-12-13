// topotek-cli --serial với gimbal giả trên pseudo-terminal. Không bao giờ mở cổng serial thật.
#include "cli_runner.h"
#include "pty_rig.h"
#include "test_support.h"

using test::CliProcess;
using test::CliResult;
using test::Pty;
using test::SerialFake;

namespace {

// Cổng 9 (discard) trên loopback: nếu CLI lỡ đi đường UDP thì gói cũng không tới thiết bị nào.
CliResult run(const std::vector<std::string>& args) {
    CliProcess process(args, 9);
    return process.wait();
}

}  // namespace

TEST_CASE(serialInfoUsesSourceU) {
    SerialFake fake;
    const CliResult result = run({"--serial", fake.path(), "--json", "info"});
    CHECK_EQ(result.code, 0);
    CHECK(result.out.find("\"zom\": \"FF0F\"") != std::string::npos);
    CHECK(fake.count('U', "VER", "00") == 1);
    CHECK(fake.count('P', "VER", "00") == 0);
}

TEST_CASE(serialGotoWaitReachesTheTarget) {
    SerialFake fake(true);
    const CliResult result = run({"--serial=" + fake.path(), "goto", "-30", "10", "--wait"});
    CHECK_EQ(result.code, 0);
    CHECK(fake.count('U', "GIM", "F4481E03E81E") == 1);
}

TEST_CASE(ctrlCStopsRateOverSerial) {
    SerialFake fake;
    CliProcess process({"--serial", fake.path(), "rate", "10", "0", "30"}, 9);
    CHECK(test::waitUntil([&] { return fake.count('U', "GSM", "0A00") == 1; }));
    process.signal(SIGINT);
    CHECK_EQ(process.wait().code, 128 + SIGINT);
    CHECK(test::waitUntil([&] { return fake.count('U', "PTZ", "00") >= 3; }));
}

TEST_CASE(dryRunPrintsSerialPacketsWithoutOpeningThePort) {
    const CliResult result = run({"--serial", "/nonexistent/port", "--dry-run", "stop"});
    CHECK_EQ(result.code, 0);
    CHECK(result.out.find("#TPUG2wPTZ00") != std::string::npos);
}

TEST_CASE(badSerialArgumentsFailBeforeSending) {
    Pty pty;
    CHECK_EQ(run({"--serial", pty.path, "--ip", "127.0.0.1", "stop"}).code, 2);
    CHECK_EQ(run({"--serial", pty.path, "--local-port", "0", "stop"}).code, 2);
    CHECK_EQ(run({"--serial=", "stop"}).code, 2);
    CHECK_EQ(run({"stop", "--serial"}).code, 2);
    const CliResult missing = run({"--serial", "/nonexistent/port", "stop"});
    CHECK_EQ(missing.code, 1);
    CHECK(missing.err.find("cannot open /nonexistent/port") != std::string::npos);
}
