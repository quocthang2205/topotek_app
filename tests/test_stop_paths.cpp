// Đường dừng: laser enable, bench tham số sai, watch khi bị hủy, logger bị nghẽn.
#include <atomic>
#include <future>
#include <thread>

#include "mock_transport.h"
#include "test_support.h"
#include "wait_until.h"

using namespace topotek;
using test::Rig;
using test::waitUntil;

namespace {

std::size_t sentCount(Rig& rig) {
    std::lock_guard<std::mutex> lock(rig.mock->mutex);
    return rig.mock->sent.size();
}

}  // namespace

TEST_CASE(enabledLaserIsTurnedOffOnDestroy) {
    Rig rig;
    CHECK(rig->lrf(LrfMode::Enable, Millis(0)).sent);
    rig.mock->takeSent();
    rig.gimbal.reset();
    CHECK_SENT(rig, "#TPPE2wLRF00", "#TPPE2wLRF00", "#TPPE2wLRF00");
}

TEST_CASE(benchRejectsBadToleranceAndFineSpeedBeforeAnyByte) {
    Rig rig;
    BenchOptions tolerance;
    tolerance.wait.toleranceDeg = 0;
    CHECK_THROWS(rig->bench(tolerance));
    BenchOptions fine;
    fine.wait.fineSpeed = 100;
    CHECK_THROWS(rig->bench(fine));
    CHECK_SENT(rig, );
}

TEST_CASE(watchReturnsAsSoonAsWaitsAreAborted) {
    Rig rig;
    std::atomic<bool> finished{false};
    std::thread watcher([&] {
        rig->watch(Millis(5000), [](AngleMode, const Attitude&) { return true; });
        finished = true;
    });
    CHECK(waitUntil([&] { return sentCount(rig) >= 2; }));
    rig->abortWaits();
    CHECK(waitUntil([&] { return finished.load(); }, std::chrono::milliseconds(1000)));
    watcher.join();
}

// Logger kẹt (ví dụ stderr không ai đọc) không được giữ chân lệnh chuyển động và lệnh dừng.
TEST_CASE(blockedLoggerDoesNotDelayCommands) {
    Rig rig;
    std::promise<void> release;
    const std::shared_future<void> gate = release.get_future().share();
    rig->setPacketLogger([gate](const RawPacket&) { gate.wait(); });
    std::atomic<bool> finished{false};
    std::thread commands([&] {
        rig->rate(10, 0);
        rig->stop();
        finished = true;
    });
    CHECK(waitUntil([&] { return sentCount(rig) == 4; }, std::chrono::milliseconds(1000)));
    CHECK(waitUntil([&] { return finished.load(); }, std::chrono::milliseconds(1000)));
    // Gói đến vẫn được xử lý.
    rig.mock->push("#tpGPCrGACF3ADFCD8FEAC30");
    CHECK(waitUntil([&] { return rig->telemetry().encoder.has_value(); }, std::chrono::milliseconds(1000)));
    release.set_value();
    commands.join();
    rig->setPacketLogger(nullptr);
}

TEST_CASE(blockedLoggerIsReportedByFlushAndTheQueueIsBounded) {
    Rig rig;
    std::promise<void> release;
    const std::shared_future<void> gate = release.get_future().share();
    rig->setPacketLogger([gate](const RawPacket&) { gate.wait(); });
    for (int i = 0; i < 4000; ++i) {
        rig->stop();  // 3 gói mỗi lần
    }
    CHECK(!rig->flushPacketLog(Millis(50)));
    CHECK(rig->stats().logDropped > 0);
    release.set_value();
    CHECK(rig->flushPacketLog(Millis(5000)));
    rig->setPacketLogger(nullptr);
}
