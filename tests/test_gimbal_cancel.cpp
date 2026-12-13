// Hủy lệnh chờ khi ứng dụng thoát, và không cho lệnh khởi động muộn vượt qua stop().
#include <thread>

#include "mock_transport.h"
#include "test_support.h"
#include "wait_until.h"

using namespace topotek;
using test::Rig;

TEST_CASE(gotoWaitStartedAfterStopSendsNothing) {
    Rig rig;
    GotoWaitOptions options;
    options.expectedEpoch = rig->motionEpoch();
    rig->stop();
    rig.mock->takeSent();
    const auto result = rig->gotoWait(10, 10, options);
    CHECK(result.cancelled && !result.reached);
    CHECK_SENT(rig, );
}

TEST_CASE(benchStartedAfterStopSendsNothing) {
    Rig rig;
    BenchOptions options;
    options.wait.expectedEpoch = rig->motionEpoch();
    rig->stop();
    rig.mock->takeSent();
    CHECK(rig->bench(options).aborted);
    CHECK_SENT(rig, );
}

TEST_CASE(abortWakesEveryWaitingCall) {
    Rig rig;
    const auto start = std::chrono::steady_clock::now();
    std::thread waiting([&] {
        rig->lrf(LrfMode::Single, Millis(20000));
        rig->info(Millis(20000));
        rig->temperatures(Millis(20000));
    });
    std::this_thread::sleep_for(Millis(50));
    rig->abortWaits();
    waiting.join();
    CHECK(test::secondsSince(start) < 5.0);
}

TEST_CASE(abortCancelsRunningBenchWithoutFurtherMotion) {
    Rig rig;
    BenchSummary summary;
    std::thread running([&] { summary = rig->bench(); });
    CHECK(test::waitUntil([&] {
        std::lock_guard<std::mutex> lock(rig.mock->mutex);
        return !rig.mock->sent.empty();
    }));
    rig->abortWaits();
    running.join();
    CHECK(summary.aborted);
    CHECK_SENT(rig, "#TPPG2wPTZ05");
    CHECK(rig->gotoWait(1, 1).cancelled);
    CHECK_SENT(rig, );
    CHECK(rig->stop());
    CHECK_SENT(rig, "#TPPG2wPTZ00", "#TPPG2wPTZ00", "#TPPG2wPTZ00");
}
