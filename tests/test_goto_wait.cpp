// gotoWait và bench với fake gimbal (mô hình giả, không phải máy thật).
#include <thread>

#include "fake_rig.h"
#include "test_support.h"
#include "wait_until.h"

using namespace topotek;
using test::FakeRig;

namespace {

GotoWaitOptions fastWait() {
    GotoWaitOptions options;
    options.pollInterval = Millis(20);
    options.attitudeTimeout = Millis(300);
    options.timeout = Millis(4000);
    return options;
}

int commandedYawHundredths(const std::string& data) {
    return decodeS16(std::string_view(data).substr(0, 4)).value_or(99999);
}

}  // namespace

TEST_CASE(compensatesFifteenPercentShortfall) {
    fake::Options fakeOptions;
    fakeOptions.model.shortfall = 0.15;
    FakeRig rig(fakeOptions);
    const auto result = rig->gotoWait(40, 20, fastWait());
    CHECK(result.reached && !result.cancelled && !result.sendFailed);
    CHECK(result.corrections >= 1 && result.corrections <= 3);
    CHECK(result.attitude && std::abs(result.attitude->yaw - 40) <= 0.2 &&
          std::abs(result.attitude->pitch - 20) <= 0.2);
    CHECK_EQ(rig.received("GIM").size(), static_cast<std::size_t>(result.corrections) + 1);
}

TEST_CASE(givesUpAfterRetriesAndClampsCorrections) {
    fake::Options fakeOptions;
    fakeOptions.model.frozen = true;
    FakeRig rig(fakeOptions);
    GotoWaitOptions options = fastWait();
    options.timeout = Millis(800);
    options.fineSpeed = 5;
    const auto result = rig->gotoWait(40, 0, options);
    CHECK(!result.reached && !result.cancelled);
    CHECK_EQ(result.corrections, 3);
    const auto commands = rig.received("GIM");
    CHECK_EQ(commands.size(), std::size_t{4});
    for (std::size_t i = 1; i < commands.size(); ++i) {
        CHECK_EQ(commandedYawHundredths(commands[i]), 5000);
        CHECK_EQ(commands[i].substr(4, 2), std::string("05"));
    }
}

TEST_CASE(correctionStaysInsideSoftwareLimits) {
    fake::Options fakeOptions;
    fakeOptions.model.shortfall = 0.15;
    GimbalOptions gimbalOptions;
    gimbalOptions.limits.yawMax = 42;
    FakeRig rig(fakeOptions, gimbalOptions);
    GotoWaitOptions options = fastWait();
    options.timeout = Millis(800);
    rig->gotoWait(40, 0, options);
    for (const auto& command : rig.received("GIM")) {
        CHECK(commandedYawHundredths(command) <= 4200);
    }
}

TEST_CASE(stopCancelsAndNoCorrectionFollows) {
    fake::Options fakeOptions;
    fakeOptions.model.frozen = true;
    FakeRig rig(fakeOptions);
    GotoWaitOptions options = fastWait();
    options.pollInterval = Millis(200);
    GotoResult result;
    std::thread worker([&] { result = rig->gotoWait(40, 0, options); });
    CHECK(test::waitUntil([&] { return !rig.received("GIM").empty(); }));
    const auto start = std::chrono::steady_clock::now();
    CHECK(rig->stop());
    worker.join();
    CHECK(test::secondsSince(start) < 1.5);
    CHECK(result.cancelled && !result.reached);
    std::this_thread::sleep_for(Millis(100));
    CHECK_EQ(rig.received("GIM").size(), std::size_t{1});
}

TEST_CASE(rejectsBadOptionsBeforeSending) {
    FakeRig rig;
    GotoWaitOptions options = fastWait();
    options.fineSpeed = 100;
    CHECK_THROWS(rig->gotoWait(1, 1, options));
    options = fastWait();
    options.toleranceDeg = 0;
    CHECK_THROWS(rig->gotoWait(1, 1, options));
    CHECK_THROWS(rig->gotoWait(1000, 1, fastWait()));
    std::this_thread::sleep_for(Millis(50));
    CHECK(rig.fake.received().empty());
}

TEST_CASE(benchReportsErrorsPerTarget) {
    fake::Options fakeOptions;
    fakeOptions.model.shortfall = 0.15;
    FakeRig rig(fakeOptions);
    BenchOptions options;
    options.wait = fastWait();
    options.homeDelay = options.settleDelay = Millis(20);
    const auto summary = rig->bench(options);
    CHECK(!summary.aborted);
    CHECK_EQ(summary.rows.size(), std::size_t{6});
    CHECK_EQ(summary.reached, 6);
    CHECK(summary.yawMax && *summary.yawMax <= 0.2 && summary.pitchMax && *summary.pitchMax <= 0.2);
    CHECK(summary.averageSeconds > 0);
    CHECK(test::waitUntil([&] { return rig.received("PTZ").size() == 2; }));
    CHECK_EQ(rig.received("PTZ"), (std::vector<std::string>{"05", "05"}));
}

TEST_CASE(stopAbortsBenchWithoutHomingAgain) {
    fake::Options fakeOptions;
    fakeOptions.model.frozen = true;
    FakeRig rig(fakeOptions);
    BenchOptions options;
    options.wait = fastWait();
    options.homeDelay = Millis(20);
    BenchSummary summary;
    std::thread worker([&] { summary = rig->bench(options); });
    CHECK(test::waitUntil([&] { return !rig.received("GIM").empty(); }));
    rig->stop();
    worker.join();
    CHECK(summary.aborted && summary.rows.empty());
    std::this_thread::sleep_for(Millis(100));
    CHECK_EQ(rig.received("PTZ"), (std::vector<std::string>{"05", "00", "00", "00"}));
    CHECK_EQ(rig.received("GIM").size(), std::size_t{1});
}
