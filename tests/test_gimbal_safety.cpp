// An toàn: không tự gửi lệnh, dừng khi hủy, callback không được chặn hay cho gimbal chạy.
#include <atomic>
#include <stdexcept>
#include <thread>

#include "responders.h"
#include "test_support.h"
#include "wait_until.h"

using namespace topotek;
using test::Rig;
using test::waitUntil;

namespace {
const std::string kGia = "#tpGPCrGIAF3B6FC170000C6";

std::vector<std::string> sentOnDestroy(const std::function<void(Gimbal&)>& use) {
    Rig rig;
    use(*rig);
    rig.mock->takeSent();
    rig.gimbal.reset();
    return rig.mock->takeSent();
}

std::vector<std::string> thrice(const std::string& body) {
    return test::packets({body, body, body});
}
}  // namespace

TEST_CASE(constructingAndDestroyingSendsNothing) {
    Rig rig;
    rig.gimbal.reset();
    CHECK_SENT(rig, );
}

TEST_CASE(destructorStopsActiveMotion) {
    CHECK_EQ(sentOnDestroy([](Gimbal& g) { g.rate(10, 0); }), thrice("#TPPG2wPTZ00"));
    CHECK_EQ(sentOnDestroy([](Gimbal& g) { g.zoom(ZoomDir::In); }), thrice("#TPPM2wZMC00"));
    CHECK_EQ(sentOnDestroy([](Gimbal& g) { g.focus(FocusAction::Near); }), thrice("#TPPM2wFCC00"));
    CHECK_EQ(sentOnDestroy([](Gimbal& g) { g.aperture(ApertureAction::More); }), thrice("#TPPM2wAPC00"));
    CHECK_EQ(sentOnDestroy([](Gimbal& g) { g.digitalZoomStep(1, DzoomStep::HoldUp); }),
             thrice("#tpPD3wDZM10E"));
    CHECK_EQ(sentOnDestroy([](Gimbal& g) { g.lrf(LrfMode::Continuous, Millis(0)); }),
             thrice("#TPPE2wLRF00"));
    CHECK_EQ(sentOnDestroy([](Gimbal& g) { g.stream(true); }),
             test::packets({"#TPPG2wGIA00", "#TPPG2wGAA00"}));
}

TEST_CASE(destructorSendsNothingOnceStopped) {
    const auto sent = sentOnDestroy([](Gimbal& g) {
        g.rate(5, 5);
        g.stop();
        g.zoom(ZoomDir::Out);
        g.zoom(ZoomDir::Stop);
        g.stream(true);
        g.stream(false);
        g.goTo(1, 1);
    });
    CHECK_EQ(sent, std::vector<std::string>{});
}

TEST_CASE(rateStaysTrackedAcrossOtherMotionCommands) {
    CHECK_EQ(sentOnDestroy([](Gimbal& g) {
                 g.rate(5, 0);
                 g.home();
             }),
             thrice("#TPPG2wPTZ00"));
}

TEST_CASE(failedSendIsReportedAndStillStoppedOnDestroy) {
    Rig rig;
    rig.mock->failSend = true;
    CHECK(!rig->rate(10, 0));
    CHECK(!rig->stop());
    CHECK(!rig->home());
    CHECK(!rig->goTo(1, 1));
    CHECK(rig->stats().sendFailures >= 4);
    rig.mock->takeSent();
    rig.gimbal.reset();
    CHECK_EQ(rig.mock->takeSent(), thrice("#TPPG2wPTZ00"));
}

TEST_CASE(handlerMayNotBlockButMayStop) {
    Rig rig;
    std::atomic<int> calls{0};
    rig->setFrameHandler([&](const Frame&) {
        CHECK(!rig->attitude(AngleMode::Gyro, Millis(5000)));
        CHECK(rig->stop());
        ++calls;
    });
    const auto start = std::chrono::steady_clock::now();
    rig.mock->push(kGia);
    CHECK(waitUntil([&] { return calls.load() == 1; }));
    CHECK(test::secondsSince(start) < 1.0);
    rig->setFrameHandler(nullptr);
}

TEST_CASE(throwingHandlerDoesNotKillIoThread) {
    Rig rig;
    rig->setFrameHandler([](const Frame&) { throw std::runtime_error("app bug"); });
    rig.mock->push(kGia);
    rig.mock->push("#tpGPCrGACF3ADFCD8FEAC30");
    CHECK(waitUntil([&] { return rig->telemetry().encoder.has_value(); }));
    CHECK(rig->telemetry().gyro.has_value());
}

TEST_CASE(blockingCallsFromHandlerReturnImmediatelyWithoutSending) {
    Rig rig;
    std::atomic<bool> finished{false};
    rig->setFrameHandler([&](const Frame&) {
        if (finished) {
            return;
        }
        CHECK(!rig->watch(Millis(3000), [](AngleMode, const Attitude&) { return true; }));
        CHECK(rig->gotoWait(1, 1).cancelled);
        CHECK(rig->bench().aborted);
        finished = true;
    });
    const auto start = std::chrono::steady_clock::now();
    rig.mock->push(kGia);
    CHECK(waitUntil([&] { return finished.load(); }, std::chrono::seconds(40)));
    CHECK(test::secondsSince(start) < 1.0);
    CHECK_SENT(rig, );
    rig->setFrameHandler(nullptr);
}
