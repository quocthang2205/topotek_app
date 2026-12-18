// Bám mục tiêu ở lớp thư viện: kiểm byte nhị phân, trạng thái và các đường dừng an toàn.
#include <cmath>
#include <limits>
#include <tuple>

#include "fake_rig.h"
#include "test_support.h"
#include "wait_until.h"

namespace {

using test::FakeRig;

std::string loc(std::uint16_t x, std::uint16_t y) {
    std::string data;
    const auto add = [&data](std::uint16_t value) {
        data.push_back(static_cast<char>(value >> 8));
        data.push_back(static_cast<char>(value));
    };
    add(x);
    add(y);
    add(62);
    add(111);
    data += '\0';
    data += '\x09';
    return data;
}

topotek::fake::Options tracking(const char* state) {
    topotek::fake::Options options;
    options.model.tracking = state;
    return options;
}

// Gói UDP tới fake sau khi lệnh gửi đã trả về, nên phải chờ rồi mới kiểm.
bool arrives(const FakeRig& rig, const std::string& id, std::size_t count) {
    return test::waitUntil([&] { return rig.received(id).size() >= count; });
}

void settle() {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

std::size_t first(const std::vector<std::string>& packets, const std::string& packet) {
    for (std::size_t i = 0; i < packets.size(); ++i) {
        if (packets[i] == packet) return i;
    }
    return packets.size();
}

}  // namespace

TEST_CASE(locUsesExactBigEndianBytesAtCornersAndCentre) {
    for (const auto& item : {std::tuple{0.0, 0.0, loc(0xFC18, 0xFC18)},
                             std::tuple{0.5, 0.5, loc(0, 0)},
                             std::tuple{1.0, 1.0, loc(1000, 1000)}}) {
        FakeRig rig;
        const auto result = rig->trackPoint(std::get<0>(item), std::get<1>(item));
        CHECK(result.sent && !result.cancelled);
        CHECK(arrives(rig, "LOC", 1));
        CHECK_EQ(rig.received("LOC"), std::vector<std::string>{std::get<2>(item)});
    }
}

TEST_CASE(invalidTrackingPointsAreRejectedWithoutSending) {
    FakeRig rig;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (const auto& point : {std::pair{-0.01, 0.5}, std::pair{1.01, 0.5}, std::pair{0.5, -0.01},
                              std::pair{0.5, 1.01}, std::pair{nan, 0.5}, std::pair{0.5, nan}}) {
        CHECK_THROWS(rig->trackPoint(point.first, point.second));
    }
    settle();
    CHECK(rig.fake.received().empty());
}

TEST_CASE(trackingStatesControlWhetherCommandsAreSent) {
    for (const char* state : {"01", "02"}) {
        FakeRig rig(tracking(state));
        const auto result = rig->trackPoint(0.5, 0.5);
        CHECK(result.sent && result.before.has_value());
        CHECK(arrives(rig, "LOC", 1));
        CHECK_EQ(rig.received("LOC"), std::vector<std::string>{loc(0, 0)});
        CHECK(rig.received("TRC").size() == 1);  // chỉ có câu hỏi TRC 00
    }
    for (const char* state : {"04", ""}) {
        FakeRig rig(tracking(state));
        const auto result = rig->trackPoint(0.5, 0.5);
        CHECK(!result.sent);
        CHECK(result.before.has_value() == (state[0] != '\0'));
        settle();
        CHECK(rig.received("LOC").empty());
    }
}

TEST_CASE(stoppedStateIsEnabledBeforeLoc) {
    FakeRig rig(tracking("00"));
    CHECK(rig->trackPoint(0.5, 0.5).sent);
    CHECK(arrives(rig, "LOC", 1));
    const auto packets = rig.fake.received();
    const auto trc = topotek::buildFrame('P', 'D', 'w', "TRC", "02");
    const auto target = topotek::buildFrame('P', 'D', 'w', "LOC", loc(0, 0));
    CHECK(first(packets, trc) < first(packets, target));
}

TEST_CASE(stopOnlyStopsTrackingWhenItWasStartedAndDoesSoBeforePtz) {
    FakeRig rig;
    rig->stop();
    CHECK(arrives(rig, "PTZ", 3));
    CHECK_EQ(rig.received("TRC"), std::vector<std::string>{});
    CHECK(rig->trackPoint(0.5, 0.5).sent);
    CHECK(arrives(rig, "LOC", 1));
    const std::size_t before = rig.fake.received().size();
    rig->stop();
    CHECK(arrives(rig, "PTZ", 6));
    const auto packets = rig.fake.received();
    const auto trc = topotek::buildFrame('P', 'D', 'w', "TRC", "01");
    const auto ptz = topotek::buildFrame('P', 'G', 'w', "PTZ", "00");
    CHECK(first(std::vector<std::string>(packets.begin() + before, packets.end()), trc) <
          first(std::vector<std::string>(packets.begin() + before, packets.end()), ptz));
}

TEST_CASE(staleExpectedEpochCancelsLoc) {
    FakeRig rig;
    const auto epoch = rig->motionEpoch();
    rig->home();
    const auto result = rig->trackPoint(0.5, 0.5, epoch);
    CHECK(result.cancelled && !result.sent);
    settle();
    CHECK(rig.received("LOC").empty());
}

TEST_CASE(destructorStopsActiveTrackingBeforePtz) {
    FakeRig rig;
    CHECK(rig->trackPoint(0.5, 0.5).sent);
    CHECK(arrives(rig, "LOC", 1));
    const std::size_t before = rig.fake.received().size();
    rig.gimbal.reset();
    CHECK(arrives(rig, "PTZ", 3));
    const auto packets = rig.fake.received();
    const std::vector<std::string> tail(packets.begin() + before, packets.end());
    CHECK(first(tail, topotek::buildFrame('P', 'D', 'w', "TRC", "01")) <
          first(tail, topotek::buildFrame('P', 'G', 'w', "PTZ", "00")));
}
