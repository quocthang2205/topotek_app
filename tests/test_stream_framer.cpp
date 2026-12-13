// Ghép, tách và đồng bộ lại luồng byte. Hạt giống cố định để lỗi lặp lại được.
#include <random>

#include "test_support.h"
#include "topotek/codec.h"
#include "topotek/packet.h"
#include "topotek/stream_framer.h"

using namespace topotek;

namespace {

// Đẩy từng khúc và lấy hết gói sau mỗi lần, như SerialTransport làm.
void pushAll(StreamFramer& framer, const std::string& bytes, std::vector<std::string>& out) {
    framer.push(bytes);
    while (auto packet = framer.next()) {
        out.push_back(*packet);
    }
}

// Đường dây im: bỏ dần gói dở cho tới khi hết.
void drainIdle(StreamFramer& framer, std::vector<std::string>& out) {
    while (framer.buffered() > 0) {
        framer.skipPartial();
        while (auto packet = framer.next()) {
            out.push_back(*packet);
        }
    }
}

std::vector<std::string> valid(const std::vector<std::string>& packets) {
    std::vector<std::string> out;
    for (const auto& packet : packets) {
        if (parseFrame(packet)) {
            out.push_back(packet);
        }
    }
    return out;
}

std::vector<std::string> samples() {
    // Trường GPS nhị phân chứa nhiều byte '#' (0x23), gói dài dùng trường độ dài 2 ký tự.
    GpsFix fix;
    fix.headingDeg = 89.95;
    fix.lonDeg = 58.9505827;
    fix.latDeg = 58.9505827;
    return {buildFrame('G', 'U', 'r', "GIA", "F3B6FC170000"),
            buildFrame('U', 'D', 'w', "GPS", encodeGps(fix)),
            buildFrame('D', 'U', kNoRw, "TMP", "13C7500FC004BE00E700F2"),
            buildFrame('E', 'U', 'w', "LRF", "00123.4"),
            buildFrame('D', 'U', 'w', "SDC", ""),
            buildFrame('G', 'U', 'r', "VER", std::string(200, '#'))};
}

}  // namespace

TEST_CASE(frameSizeMatchesBuiltPackets) {
    for (const auto& packet : samples()) {
        CHECK_EQ(frameSize(packet).value_or(0), packet.size());
    }
    CHECK(!frameSize("#t"));
    CHECK(!frameSize("#tpUD2wP"));
    CHECK_EQ(frameSize("#XYUD2wPTZ").value_or(1), std::size_t{0});
    CHECK_EQ(frameSize("#tpUDZwPTZ").value_or(1), std::size_t{0});
}

TEST_CASE(packetsSurviveOneByteAtATime) {
    StreamFramer framer;
    std::vector<std::string> out;
    for (const auto& packet : samples()) {
        for (const char byte : packet) {
            pushAll(framer, std::string(1, byte), out);
        }
    }
    CHECK_EQ(out, samples());
    CHECK_EQ(framer.buffered(), std::size_t{0});
}

TEST_CASE(binaryPayloadContainingAPacketStaysWhole) {
    const std::string inner = buildFrame('U', 'G', 'w', "PTZ", "00");
    const std::string outer = buildFrame('U', 'D', 'w', "UAV", "##" + inner + "#tp");
    StreamFramer framer;
    std::vector<std::string> out;
    for (std::size_t i = 0; i < outer.size(); i += 3) {
        pushAll(framer, outer.substr(i, 3), out);
    }
    CHECK_EQ(out, std::vector<std::string>{outer});
}

TEST_CASE(randomCutsAndGarbageKeepEveryPacketInOrder) {
    std::mt19937 random(20261213);
    const auto packets = samples();
    for (int round = 0; round < 300; ++round) {
        std::string stream;
        std::vector<std::string> expected;
        for (int i = 0; i < 8; ++i) {
            // Rác ngẫu nhiên, đôi khi là đầu gói giả.
            for (std::size_t n = random() % 12; n > 0; --n) {
                stream += static_cast<char>(random() % 256);
            }
            if (random() % 4 == 0) {
                stream += random() % 2 == 0 ? "#tPPDFF" : "#TpPDFFFF";
            }
            const auto& packet = packets[random() % packets.size()];
            stream += packet;
            expected.push_back(packet);
        }
        StreamFramer framer;
        std::vector<std::string> out;
        for (std::size_t done = 0; done < stream.size();) {
            const std::size_t step = 1 + random() % 40;
            pushAll(framer, stream.substr(done, step), out);
            done += step;
        }
        drainIdle(framer, out);
        CHECK_EQ(valid(out), expected);
    }
}

TEST_CASE(corruptPacketIsReportedOnceAndTheNextOneSurvives) {
    const std::string good = buildFrame('G', 'U', 'r', "ROT", "00");
    std::string bad = good;
    bad.back() = bad.back() == '0' ? '1' : '0';
    StreamFramer framer;
    std::vector<std::string> out;
    pushAll(framer, bad + good, out);
    CHECK_EQ(out, (std::vector<std::string>{bad, good}));
}

TEST_CASE(truncatedPacketDoesNotBlockTheNextOne) {
    const std::string good = buildFrame('G', 'U', 'r', "ROT", "00");
    StreamFramer framer;
    std::vector<std::string> out;
    pushAll(framer, "#tPPDFF" + good, out);
    CHECK(out.empty());  // còn chờ 255 byte đã khai
    drainIdle(framer, out);
    CHECK_EQ(valid(out), std::vector<std::string>{good});
}

TEST_CASE(oversizedLengthIsSkippedWithoutWaiting) {
    const std::string good = buildFrame('G', 'U', 'r', "ROT", "00");
    StreamFramer framer;
    std::vector<std::string> out;
    pushAll(framer, "#TpPDFFFFrVER" + good, out);
    CHECK_EQ(out, std::vector<std::string>{good});
}

TEST_CASE(bufferStaysBoundedAndRecovers) {
    StreamFramer framer;
    framer.push(std::string(1 << 20, '#'));
    CHECK(framer.buffered() <= StreamFramer::kMaxBuffered);
    for (int i = 0; i < 100; ++i) {
        framer.push("#tPPDFF" + std::string(100, 'x'));
        CHECK(framer.buffered() <= StreamFramer::kMaxBuffered);
    }
    std::vector<std::string> out;
    const std::string good = buildFrame('G', 'U', 'r', "ROT", "00");
    pushAll(framer, good, out);
    drainIdle(framer, out);
    CHECK_EQ(valid(out), std::vector<std::string>{good});
}

TEST_CASE(randomBytesNeverBreakTheFramer) {
    std::mt19937 random(1);
    const std::string alphabet("#TtPp0123456789ABCDEFrwMS\x00\xff", 27);
    StreamFramer framer;
    std::vector<std::string> out;
    for (int i = 0; i < 20000; ++i) {
        std::string chunk;
        for (std::size_t n = random() % 32; n > 0; --n) {
            chunk += alphabet[random() % alphabet.size()];
        }
        pushAll(framer, chunk, out);
        CHECK(framer.buffered() <= StreamFramer::kMaxBuffered);
        out.clear();
    }
}
