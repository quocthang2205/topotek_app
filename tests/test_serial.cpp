// SerialTransport và Gimbal qua pseudo-terminal. Không bao giờ mở cổng serial thật.
#include <cstdio>

#include "pty_rig.h"
#include "test_support.h"
#include "topotek/gimbal.h"
#include "topotek/serial_transport.h"

using namespace topotek;
using test::Pty;
using test::SerialFake;

namespace {

std::unique_ptr<SerialTransport> openOrThrow(const std::string& path) {
    std::string error;
    auto transport = SerialTransport::open(path, error);
    if (!transport) {
        throw std::runtime_error(error);
    }
    return transport;
}

std::unique_ptr<Gimbal> gimbalOn(const SerialFake& fake) {
    GimbalOptions options;
    options.source = 'U';
    return std::make_unique<Gimbal>(openOrThrow(fake.path()), options);
}

}  // namespace

TEST_CASE(openRejectsMissingNonTtyAndBusyPorts) {
    std::string error;
    CHECK(!SerialTransport::open("/nonexistent/port", error));
    CHECK(error.find("cannot open") != std::string::npos);
    CHECK(!SerialTransport::open("/dev/null", error));
    CHECK(error.find("not a serial port") != std::string::npos);
    Pty pty;
    const auto first = openOrThrow(pty.path);
    CHECK(!SerialTransport::open(pty.path, error));
    CHECK(error.find("already in use") != std::string::npos);
}

// Pty bỏ qua tốc độ trên dây, nên chỉ kiểm được cấu hình đã đặt.
TEST_CASE(openSets115200EightBitsRaw) {
    Pty pty;
    const auto transport = openOrThrow(pty.path);
    termios settings{};
    CHECK(::tcgetattr(pty.holder, &settings) == 0);
    CHECK_EQ(::cfgetospeed(&settings), speed_t{B115200});
    CHECK_EQ(::cfgetispeed(&settings), speed_t{B115200});
    CHECK_EQ(settings.c_cflag & CSIZE, tcflag_t{CS8});
    CHECK(!(settings.c_cflag & (PARENB | CSTOPB | CRTSCTS)));
    CHECK(!(settings.c_lflag & (ICANON | ECHO | ISIG)));
    CHECK(!(settings.c_iflag & (IXON | IXOFF | ICRNL | ISTRIP)));
    CHECK(!(settings.c_oflag & OPOST));
}

TEST_CASE(bytesPassUnchangedInBothDirections) {
    Pty pty;
    const auto transport = openOrThrow(pty.path);
    // NUL, CR, LF, XON, XOFF, Ctrl+C, DEL, 0xFF: những byte terminal thường đổi hoặc nuốt.
    const std::string data("\x00\r\n\x11\x13\x03\x7f\xff#", 9);
    const std::string packet = buildFrame('U', 'D', 'w', "GPS", data);
    CHECK(transport->send(packet));
    CHECK_EQ(pty.read(packet.size()), packet);
    pty.write(packet);
    CHECK_EQ(transport->receive(Millis(500)).value_or(""), packet);
}

TEST_CASE(receiveJoinsPiecesAndRecoversFromTruncation) {
    Pty pty;
    const auto transport = openOrThrow(pty.path);
    const std::string packet = buildFrame('G', 'U', 'r', "ROT", "00");
    pty.write(packet.substr(0, 4));
    CHECK(!transport->receive(Millis(20)));
    pty.write(packet.substr(4));
    CHECK_EQ(transport->receive(Millis(500)).value_or(""), packet);
    pty.write("#tPPDFF" + packet);  // đầu gói giả rồi đường dây im
    const auto start = std::chrono::steady_clock::now();
    std::string got;
    while (got != packet && test::secondsSince(start) < 2.0) {
        got = transport->receive(Millis(100)).value_or("");
    }
    CHECK_EQ(got, packet);
}

TEST_CASE(receiveTimesOutInsteadOfSpinningWhenTheLineIsGone) {
    Pty pty;
    const auto transport = openOrThrow(pty.path);
    pty.closeMaster();
    const auto start = std::chrono::steady_clock::now();
    CHECK(!transport->receive(Millis(100)));
    CHECK(test::secondsSince(start) >= 0.09);
    CHECK(!transport->send("#TPUG2wPTZ00"));
}

TEST_CASE(sendGivesUpWhenNothingDrainsThePort) {
    Pty pty;
    const auto transport = openOrThrow(pty.path);
    const std::string big(1 << 20, 'x');  // lớn hơn mọi bộ đệm, không ai đọc
    const auto start = std::chrono::steady_clock::now();
    CHECK(!transport->send(big));
    CHECK(test::secondsSince(start) < 2.0);
}

TEST_CASE(gimbalWorksOverANoisySplitStream) {
    SerialFake fake(true);
    const auto gimbal = gimbalOn(fake);
    for (int i = 0; i < 5; ++i) {
        CHECK_EQ(gimbal->zoomPosition().value_or(0), -241);
        CHECK_EQ(gimbal->focusPosition().value_or(0), 50);
    }
    CHECK(gimbal->goTo(10.0, 20.0));
    const auto attitude = gimbal->attitude();
    CHECK(attitude && attitude->yaw == 10.0 && attitude->pitch == 20.0);
    CHECK(gimbal->record(RecordAction::Start).has_value());
    CHECK(fake.count('U', "ZOM", "00") >= 5);
    CHECK(fake.count('P', "ZOM", "00") == 0);
}

TEST_CASE(destroyingTheGimbalStopsMotionOverSerial) {
    SerialFake fake;
    {
        const auto gimbal = gimbalOn(fake);
        CHECK(gimbal->rate(10, 0));
    }
    CHECK(test::waitUntil([&] { return fake.count('U', "PTZ", "00") == 3; }));
}
