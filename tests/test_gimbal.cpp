// Hành vi luồng IO: trùng gói, gói hỏng, timeout, dừng khi hủy, callback, nhiều luồng.
#include <atomic>
#include <thread>

#include "responders.h"
#include "test_support.h"
#include "wait_until.h"

using namespace topotek;
using test::Rig;
using test::waitUntil;

namespace {
const std::string kGia = "#tpGPCrGIAF3B6FC170000C6";

}  // namespace

TEST_CASE(duplicatePacketsAreDroppedWithinWindow) {
    GimbalOptions options;
    options.duplicateWindow = Millis(200);
    Rig rig(options);
    std::atomic<int> frames{0};
    rig->setFrameHandler([&](const Frame&) { ++frames; });
    rig.mock->push(kGia);
    rig.mock->push(kGia);
    CHECK(waitUntil([&] { return rig->stats().duplicates == 1; }));
    CHECK_EQ(frames.load(), 1);
    std::this_thread::sleep_for(Millis(250));
    rig.mock->push(kGia);
    CHECK(waitUntil([&] { return frames.load() == 2; }));
    CHECK_EQ(rig->stats().duplicates, std::uint64_t{1});
}

TEST_CASE(repeatedIdenticalQueryIsNotMistakenForDuplicate) {
    GimbalOptions options;
    options.duplicateWindow = Millis(200);
    Rig rig(options);
    test::answerReads(rig, {{"ZOM", "0001"}});
    const auto start = std::chrono::steady_clock::now();
    CHECK_EQ(rig->zoomPosition().value_or(0), 1);
    CHECK_EQ(rig->zoomPosition().value_or(0), 1);
    const double spent = test::secondsSince(start);
    CHECK(spent >= 0.19 && spent < 1.0);  // câu thứ hai chờ hết cửa sổ rồi mới gửi
}

TEST_CASE(corruptPacketsAreRejectedAndCounted) {
    Rig rig;
    std::atomic<int> frames{0};
    rig->setFrameHandler([&](const Frame&) { ++frames; });
    rig.mock->push("#tpGPCrGIAF3B6FC170000C7");
    rig.mock->push("#tpGPCrGIAF3B6FC17");
    rig.mock->push("garbage");
    rig.mock->push("#TPMU2wERE!!30");
    CHECK(waitUntil([&] { return rig->stats().received == 4; }));
    CHECK_EQ(rig->stats().rejected, std::uint64_t{3});
    CHECK_EQ(rig->stats().errorReplies, std::uint64_t{1});
    CHECK_EQ(frames.load(), 1);
    CHECK(!rig->telemetry().gyro);
}

TEST_CASE(queryTimesOutAfterThreeAttempts) {
    Rig rig;
    const auto start = std::chrono::steady_clock::now();
    CHECK(!rig->attitude(AngleMode::Gyro, Millis(100)));
    const double spent = test::secondsSince(start);
    CHECK(spent >= 0.14 && spent < 1.5);
    CHECK_SENT(rig, "#TPPG2rGIC00", "#TPPG2rGIC00", "#TPPG2rGIC00");
}

TEST_CASE(queryIgnoresUnrelatedShortAndCorruptReplies) {
    Rig rig;
    rig.mock->respond = [](const std::string&) {
        return std::vector<std::string>{"#tpMP4rZOMFF0F43", test::packet("#tpMP4rFOC0001"),
                                        test::packet("#TPMP2wZOM00"), "#tpMP4rZOMFF0F42"};
    };
    CHECK_EQ(rig->zoomPosition().value_or(0), -241);
}

TEST_CASE(continuousStreamDoesNotExtendTimeout) {
    Rig rig;
    std::atomic<bool> done{false};
    std::thread pusher([&] {
        for (int i = 0; !done && i < 1000; ++i) {
            rig.mock->push(i % 2 == 0 ? kGia : test::packet("#tpDPBwLONE00000.0000"));
            std::this_thread::sleep_for(Millis(1));
        }
    });
    const auto start = std::chrono::steady_clock::now();
    CHECK(!rig->read('M', "ZOM", "00", Millis(100)));
    CHECK(test::secondsSince(start) < 0.6);
    done = true;
    pusher.join();
}

TEST_CASE(loggerSeesBothDirections) {
    Rig rig;
    test::answerReads(rig, {{"ROT", "00"}});
    std::mutex mutex;
    std::vector<std::string> log;
    rig->setPacketLogger([&](const RawPacket& raw) {
        std::lock_guard<std::mutex> lock(mutex);
        log.push_back((raw.outgoing ? "-> " : "<- ") + raw.bytes);
    });
    CHECK(rig->read('D', "ROT").has_value());
    rig->setPacketLogger(nullptr);
    CHECK_EQ(log, (std::vector<std::string>{"-> " + test::packet("#TPPD2rROT00"),
                                            "<- " + test::packet("#TPDP2rROT00")}));
}

TEST_CASE(commandsAndTelemetryFromManyThreads) {
    Rig rig;
    test::answerReads(rig, {{"GIC", "F3B6FC170000"}, {"ZOM", "0001"}});
    std::atomic<bool> done{false};
    std::atomic<int> frames{0};
    std::vector<std::thread> threads;
    const auto loop = [&](std::function<void()> body) {
        threads.emplace_back([&done, body] {
            while (!done) {
                body();
                std::this_thread::sleep_for(Millis(1));
            }
        });
    };
    loop([&] { rig->attitude(AngleMode::Gyro, Millis(60)); });
    loop([&] { rig->zoomPosition(); });
    loop([&] { rig->rate(1, 1); rig->stop(); });
    loop([&] { rig->zoom(ZoomDir::In); rig->zoom(ZoomDir::Stop); rig->stream(true); rig->stream(false); });
    loop([&] { rig->telemetry(); rig->stats(); rig.mock->push("#tpGPCrGACF3ADFCD8FEAC30"); });
    loop([&] {
        rig->setFrameHandler([&](const Frame&) { ++frames; });
        rig->setPacketLogger([](const RawPacket&) {});
        rig->lrf(LrfMode::Single, Millis(5));
    });
    std::this_thread::sleep_for(Millis(500));
    done = true;
    for (auto& thread : threads) {
        thread.join();
    }
    CHECK(frames.load() > 0);
    CHECK(rig->telemetry().gyro.has_value());
}
