// UdpTransport và fake gimbal qua loopback: cổng bận, rơi gói, lặp, trễ, CRC sai, nguồn lạ.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <thread>

#include "fake_rig.h"
#include "test_support.h"
#include "wait_until.h"

using namespace topotek;
using test::FakeRig;

TEST_CASE(openReportsBusyPortAndBadAddress) {
    std::string error;
    const auto first = UdpTransport::open({"127.0.0.1", 9003, 0}, error);
    CHECK(first != nullptr);
    CHECK(!UdpTransport::open({"127.0.0.1", 9003, first->localPort()}, error));
    CHECK(error.find("already in use") != std::string::npos);
    CHECK(!UdpTransport::open({"999.1.1.1", 9003, 0}, error));
    CHECK(!UdpTransport::open({"127.0.0.1", 0, 0}, error));
    CHECK(error.find("invalid device address") != std::string::npos);
}

TEST_CASE(receiveTimesOutAndIgnoresOtherHosts) {
    std::string error;
    const auto transport = UdpTransport::open({"127.0.0.1", 9003, 0}, error);
    CHECK(transport != nullptr);
    const auto start = std::chrono::steady_clock::now();
    CHECK(!transport->receive(Millis(50)));
    CHECK(test::secondsSince(start) >= 0.045);

    // Gói từ 127.0.0.2 gửi tới 127.0.0.1: nguồn không phải IP gimbal nên bị bỏ.
    const int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in from{};
    from.sin_family = AF_INET;
    ::inet_pton(AF_INET, "127.0.0.2", &from.sin_addr);
    CHECK(::bind(fd, reinterpret_cast<sockaddr*>(&from), sizeof(from)) == 0);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(transport->localPort());
    ::inet_pton(AF_INET, "127.0.0.1", &to.sin_addr);
    CHECK(::sendto(fd, "#TPPG2wPTZ0065", 14, 0, reinterpret_cast<sockaddr*>(&to), sizeof(to)) == 14);
    CHECK(!transport->receive(Millis(100)));
    ::close(fd);
}

TEST_CASE(duplicatedRepliesAreFiltered) {
    FakeRig rig;
    CHECK_EQ(rig->zoomPosition().value_or(0), -241);
    CHECK(test::waitUntil([&] { return rig->stats().duplicates == 1; }));
    CHECK_EQ(rig->stats().received, std::uint64_t{1});
}

TEST_CASE(attitudeSurvivesDroppedRequests) {
    fake::Options options;
    options.dropEvery = 2;
    FakeRig rig(options);
    for (int i = 0; i < 4; ++i) {
        CHECK(rig->attitude(AngleMode::Gyro, Millis(200)).has_value());
    }
    CHECK(rig.received("GIC").size() > 4);
}

TEST_CASE(delayedReplyBeyondTimeoutIsNotAccepted) {
    fake::Options options;
    options.delay = Millis(150);
    FakeRig rig(options);
    CHECK(!rig->read('D', "ROT", "00", Millis(40)));
    CHECK(rig->read('D', "VID", "00", Millis(1000)).value_or("") == "11");
}

TEST_CASE(corruptCrcFromDeviceTimesOut) {
    fake::Options options;
    options.corruptCrc = true;
    FakeRig rig(options);
    CHECK(!rig->read('D', "ROT", "00", Millis(100)));
    CHECK(rig->stats().rejected >= 1);
}

TEST_CASE(unknownIdGetsErrorReply) {
    FakeRig rig;
    CHECK(!rig->read('D', "XYZ", "00", Millis(100)));
    CHECK_EQ(rig->stats().errorReplies, std::uint64_t{1});
}

TEST_CASE(watchReceivesStreamedAttitude) {
    FakeRig rig;
    std::atomic<int> gyro{0};
    std::atomic<int> encoder{0};
    CHECK(rig->watch(Millis(450), [&](AngleMode mode, const Attitude&) {
        ++(mode == AngleMode::Gyro ? gyro : encoder);
        return true;
    }));
    CHECK(gyro.load() >= 2 && encoder.load() >= 2);
    CHECK(test::waitUntil([&] { return rig.received("GAA").size() == 4; }));
    CHECK_EQ(rig.received("GIA"), (std::vector<std::string>{"01", "00", "00", "00"}));
}

TEST_CASE(captureSensorsAndLaserEndToEnd) {
    fake::Options options;
    options.thermalPush = true;
    FakeRig rig(options);
    CHECK(rig->record(RecordAction::Start).has_value());
    CHECK(rig->snap().has_value());
    CHECK(rig->sdInfo().totalMb == 59392);
    CHECK(rig->temperatures(Millis(300)).has_value());
    CHECK(rig->temperatureRegion(1, 2).has_value());
    CHECK(rig->lrf(LrfMode::Single, Millis(200)).distanceM == 123.4);
}
