// CLI: mag <x>, dzoom, đọc bitrate, và lệnh gửi lỗi giữa chừng.
#include <csignal>

#include "cli_runner.h"
#include "pty_rig.h"
#include "test_support.h"

namespace {

using test::CliProcess;
using test::CliRig;

topotek::fake::Options mute() {
    topotek::fake::Options options;
    options.dropEvery = 1;
    return options;
}

TEST_CASE(setMagnificationReadsBackTheRegister) {
    CliRig rig;
    const auto result = rig.run({"mag", "2.0"});
    CHECK_EQ(result.code, 0);
    CHECK_EQ(result.out, std::string("mul=0010\n"));
    CHECK_EQ(rig.count("MUL", "0020"), 1);
    CliRig silent(mute());
    CHECK_EQ(silent.run({"mag", "2.0"}).code, 1);
}

TEST_CASE(digitalZoomReadAndSteps) {
    CliRig rig;
    CHECK_EQ(rig.run({"dzoom", "read"}).out, std::string("termal_x=1.0 gorunur_x=2.0\n"));
    CHECK_EQ(rig.run({"dzoom", "1", "up"}).code, 0);
    CHECK_EQ(rig.run({"dzoom", "1", "down"}).code, 0);
    CHECK_EQ(rig.run({"dzoom", "1", "stop"}).code, 0);
    CHECK_EQ(rig.count("DZM", "10A"), 1);
    CHECK_EQ(rig.count("DZM", "10B"), 1);
    CHECK_EQ(rig.count("DZM", "10E"), 3);
    CliRig silent(mute());
    CHECK_EQ(silent.run({"dzoom", "read"}).code, 1);
}

TEST_CASE(bitrateRead) {
    CliRig rig;
    const auto result = rig.run({"bitrate", "read"});
    CHECK_EQ(result.code, 0);
    CHECK_EQ(result.out, std::string("bitrate=K0\n"));
    CliRig silent(mute());
    CHECK_EQ(silent.run({"bitrate", "read"}).code, 1);
}

TEST_CASE(noCardBlocksStartAndSnapButNeverStop) {
    topotek::fake::Options options;
    options.model.noCard = true;
    CliRig rig(options);
    const auto start = rig.run({"rec", "on"});
    CHECK_EQ(start.code, 1);
    CHECK(start.out.find("gimbal reports no TF card") != std::string::npos);
    CHECK_EQ(rig.count("REC", "01"), 0);
    CHECK_EQ(rig.run({"rec", "toggle"}).code, 1);
    CHECK_EQ(rig.count("REC", "0A"), 0);
    CHECK_EQ(rig.run({"snap"}).code, 1);
    CHECK_EQ(rig.count("CAP"), 0);
    CHECK_EQ(rig.run({"rec", "off"}).code, 0);
    CHECK_EQ(rig.count("REC", "00"), 1);
}

TEST_CASE(recordFallsBackToStateWhenFileFeedbackIsMissing) {
    topotek::fake::Options options;
    options.model.noRecordFeedback = true;
    CliRig rig(options);
    const auto start = rig.run({"rec", "on"});
    CHECK_EQ(start.code, 0);
    CHECK(start.out.find("recording=True") != std::string::npos);
    CHECK(start.out.find("gimbal reports recording") != std::string::npos);
    const auto stop = rig.run({"rec", "off"});
    CHECK_EQ(stop.code, 0);
    CHECK(stop.out.find("recording=False") != std::string::npos);
}

// Rút "cáp" trong lúc đang quay: lệnh dừng không gửi được thì phải báo lỗi.
TEST_CASE(failedSendExitsOne) {
    test::Pty pty;
    CliProcess process({"--serial", pty.path, "rate", "10", "0", "1"}, 9);
    const std::size_t rateBytes = topotek::buildFrame('U', 'G', 'w', "GSM", "0A00").size();
    CHECK_EQ(pty.read(rateBytes).size(), rateBytes);
    pty.closeMaster();
    const auto result = process.wait();
    CHECK_EQ(result.code, 1);
    CHECK(result.err.find("could not be sent") != std::string::npos);
}

}  // namespace
