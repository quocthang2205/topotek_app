// Byte gửi ra của các lệnh: attitude, watch, stop, home, down90, ymode, calibrate, motor,
// goto, goto --wait, yaw, pitch, rate, bench.
#include <atomic>
#include <cmath>
#include <limits>
#include <thread>

#include "responders.h"
#include "test_support.h"

using namespace topotek;
using test::Rig;

TEST_CASE(attitudeQueriesAndDecodes) {
    Rig rig;
    test::answerReads(rig, {{"GIC", "F3B6FC170000"}, {"GAC", "F3ADFCD8FEAC"}});
    const auto gyro = rig->attitude(AngleMode::Gyro);
    CHECK(gyro && gyro->yaw == -31.46 && gyro->pitch == -10.01);
    CHECK_SENT(rig, "#TPPG2rGIC00");
    const auto encoder = rig->attitude(AngleMode::Encoder);
    CHECK(encoder && encoder->yaw == -31.55 && encoder->roll == -3.4);
    CHECK_SENT(rig, "#TPPG2rGAC00");
}

TEST_CASE(watchEnablesAndDisablesStreams) {
    Rig rig;
    // Phát lặp như luồng thật: watch() chỉ bắt đầu nghe sau khi đã gửi lệnh bật, nên một gói duy
    // nhất trả ngay lúc gửi có thể tới trước khi có người nghe.
    std::atomic<bool> done{false};
    std::thread stream([&] {
        while (!done) {
            rig.mock->push(test::packet("#tpGPCrGIAF3B6FC170000"));
            std::this_thread::sleep_for(Millis(10));
        }
    });
    int samples = 0;
    CHECK(rig->watch(Millis(2000), [&](AngleMode mode, const Attitude& a) {
        ++samples;
        CHECK(mode == AngleMode::Gyro && a.pitch == -10.01);
        return false;
    }));
    done = true;
    stream.join();
    CHECK_EQ(samples, 1);
    CHECK_SENT(rig, "#TPPG2wGIA01", "#TPPG2wGAA01", "#TPPG2wGIA00", "#TPPG2wGIA00", "#TPPG2wGIA00",
               "#TPPG2wGAA00", "#TPPG2wGAA00", "#TPPG2wGAA00");
}

TEST_CASE(stopHomeAndPtzCodes) {
    Rig rig;
    CHECK(rig->stop());
    CHECK_SENT(rig, "#TPPG2wPTZ00", "#TPPG2wPTZ00", "#TPPG2wPTZ00");
    CHECK(rig->home());
    CHECK_SENT(rig, "#TPPG2wPTZ05");
    CHECK(rig->down90());
    CHECK_SENT(rig, "#TPPG2wPTZ0A");
    CHECK(rig->yawMode(YawMode::Lock) && rig->yawMode(YawMode::Follow) && rig->yawMode(YawMode::Toggle));
    CHECK_SENT(rig, "#TPPG2wPTZ06", "#TPPG2wPTZ07", "#TPPG2wPTZ08");
    CHECK(rig->calibrate());
    CHECK_SENT(rig, "#TPPG2wPTZ09");
    CHECK(rig->motor(true) && rig->motor(false));
    CHECK_SENT(rig, "#TPPG2wGMS01", "#TPPG2wGMS00");
}

TEST_CASE(gotoBothAxesAndSingleAxes) {
    Rig rig;
    CHECK(rig->goTo(10, -5));
    CHECK_SENT(rig, "#tpPGCwGIM03E81EFE0C1E");
    CHECK(rig->goTo(10, -5, std::nullopt, {99, AngleMode::Encoder, false}));
    CHECK_SENT(rig, "#tpPGCwGAM03E863FE0C63");
    CHECK(rig->goTo(10, std::nullopt));
    CHECK_SENT(rig, "#tpPG6wGIY03E81E");
    CHECK(rig->goTo(std::nullopt, -5));
    CHECK_SENT(rig, "#tpPG6wGIPFE0C1E");
    CHECK(rig->goTo(std::nullopt, std::nullopt, 10));
    CHECK_SENT(rig, "#tpPG6wGIR03E81E");
    CHECK(rig->goTo(10, -5, 1, {30, AngleMode::Encoder, false}));
    CHECK_SENT(rig, "#tpPG6wGAY03E81E", "#tpPG6wGAPFE0C1E", "#tpPG6wGAR00641E");
}

TEST_CASE(gotoRejectsBadInputWithoutSending) {
    Rig rig;
    CHECK_THROWS(rig->goTo(281, 0));
    CHECK_THROWS(rig->goTo(0, -31));
    CHECK_THROWS(rig->goTo(0, 121));
    CHECK_THROWS(rig->goTo(std::nan(""), 0));
    CHECK_THROWS(rig->goTo(0, 0, std::nullopt, {0, AngleMode::Gyro, false}));
    CHECK_THROWS(rig->goTo(0, 0, std::nullopt, {100, AngleMode::Gyro, false}));
    CHECK_THROWS(rig->goTo(std::nullopt, std::nullopt));
    CHECK_THROWS(rig->goTo(10, 0, 400));  // roll sai thì yaw/pitch cũng không được gửi
    CHECK_THROWS(rig->goTo(330, 0, std::nullopt, {30, AngleMode::Gyro, true}));
    CHECK_SENT(rig, );
    CHECK(rig->goTo(281, -31, std::nullopt, {30, AngleMode::Gyro, true}));
    CHECK_EQ(rig.mock->takeSent().size(), std::size_t{1});
}

TEST_CASE(limitsAndSourceComeFromOptions) {
    GimbalOptions options;
    options.source = 'U';
    options.limits.yawMax = 150;
    Rig rig(options);
    CHECK_THROWS(rig->goTo(151, 0));
    CHECK(rig->home());
    CHECK_SENT(rig, "#TPUG2wPTZ05");
}

TEST_CASE(gotoWaitSendsGotoThenPolls) {
    Rig rig;
    test::answerReads(rig, {{"GIC", "03E803E80000"}});
    GotoWaitOptions options;
    options.pollInterval = Millis(5);
    const auto result = rig->gotoWait(10, 10, options);
    CHECK(result.reached && result.corrections == 0 && !result.cancelled);
    CHECK_SENT(rig, "#tpPGCwGIM03E81E03E81E", "#TPPG2rGIC00");
}

TEST_CASE(rateSendsSignedSpeeds) {
    Rig rig;
    CHECK(rig->rate(-10, 30));
    CHECK_SENT(rig, "#tpPG4wGSMF61E");
    CHECK_THROWS(rig->rate(100, 0));
    CHECK_THROWS(rig->rate(0, -100));
    CHECK_SENT(rig, );
}

TEST_CASE(benchHomesVisitsTargetsAndHomesAgain) {
    Rig rig;
    test::answerReads(rig, {{"GIC", "03E803E80000"}});  // luôn báo (10, 10)
    BenchOptions options;
    options.count = 2;
    options.homeDelay = options.settleDelay = Millis(1);
    options.wait.pollInterval = Millis(5);
    options.wait.timeout = Millis(60);
    int rows = 0;
    const auto summary = rig->bench(options, [&](const BenchRow&) { ++rows; });
    CHECK(!summary.aborted && rows == 2 && summary.rows.size() == 2);
    CHECK_EQ(summary.reached, 1);
    CHECK(summary.yawMax && *summary.yawMax == 25.0);
    std::vector<std::string> motion;
    for (const auto& sent : rig.mock->takeSent()) {
        if (sent.find("GIC") == std::string::npos) {
            motion.push_back(sent);
        }
    }
    CHECK(motion.size() >= 4);
    CHECK_EQ(motion.front(), test::packet("#TPPG2wPTZ05"));
    CHECK_EQ(motion.back(), test::packet("#TPPG2wPTZ05"));
    CHECK_EQ(motion[1], test::packet("#tpPGCwGIM03E81E03E81E"));
    CHECK_EQ(motion[2], test::packet("#tpPGCwGIMFA241E09C41E"));
}

TEST_CASE(benchRejectsTargetsOutsideLimitsBeforeMoving) {
    GimbalOptions options;
    options.limits.yawMax = 15;  // đích (20, 0) nằm ngoài
    Rig rig(options);
    CHECK_THROWS(rig->bench());
    CHECK_SENT(rig, );
}
