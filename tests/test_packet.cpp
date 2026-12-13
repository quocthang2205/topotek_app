#include <random>
#include <stdexcept>

#include "mock_transport.h"
#include "test_support.h"
#include "topotek/packet.h"

using namespace topotek;

namespace {

// Sao vào vùng nhớ đúng kích thước để AddressSanitizer bắt được đọc lố.
std::optional<Frame> parseExact(const std::string& bytes) {
    const std::vector<char> exact(bytes.begin(), bytes.end());
    return parseFrame(std::string_view(exact.data(), exact.size()));
}

}  // namespace

TEST_CASE(goldenVectorsBuildByteForByte) {
    CHECK_EQ(buildFrame('P', 'G', 'w', "PTZ", "00"), std::string("#TPPG2wPTZ0065"));
    CHECK_EQ(buildFrame('U', 'D', 'w', "REC", "0A"), std::string("#TPUD2wREC0A54"));
    CHECK_EQ(buildFrame('U', 'G', 'w', "GSY", "E2"), std::string("#TPUG2wGSYE276"));
    CHECK_EQ(buildFrame('U', 'G', 'w', "GAY", "EF0732"), std::string("#tpUG6wGAYEF073288"));
    CHECK_EQ(buildFrame('U', 'G', 'w', "GIY", "EF0732"), std::string("#tpUG6wGIYEF073290"));
    CHECK_EQ(buildFrame('U', 'G', 'r', "GIC", "00"), std::string("#TPUG2rGIC003A"));
    CHECK_EQ(buildFrame('U', 'G', 'r', "GAC", "00"), std::string("#TPUG2rGAC0032"));
    CHECK_EQ(buildFrame('U', 'M', 'w', "ZFP", "FFB40032"), std::string("#tpUM8wZFPFFB400320F"));
    CHECK_EQ(buildFrame('U', 'M', 'w', "MUL", "0123"), std::string("#tpUM4wMUL012308"));
    CHECK_EQ(buildFrame('P', 'D', 'w', "DZM", "20F140"), std::string("#tpPD6wDZM20F14070"));
}

TEST_CASE(headerDependsOnDataLength) {
    const auto head = [](std::size_t n) {
        const std::string frame = buildFrame('P', 'D', 'w', "ABC", std::string(n, 'x'));
        const auto parsed = parseExact(frame);
        CHECK(parsed && parsed->data.size() == n);
        return frame.substr(0, frame.find('w'));
    };
    CHECK_EQ(head(0), std::string("#tpPD0"));
    CHECK_EQ(head(2), std::string("#TPPD2"));
    CHECK_EQ(head(15), std::string("#tpPDF"));
    CHECK_EQ(head(16), std::string("#tPPD10"));
    CHECK_EQ(head(255), std::string("#tPPDFF"));
    CHECK_EQ(head(256), std::string("#TpPD0100"));
    CHECK_EQ(head(0xFFFF), std::string("#TpPDFFFF"));
}

TEST_CASE(buildRejectsBadInput) {
    CHECK_THROWS(buildFrame('P', 'G', 'w', "PT", "00"));
    CHECK_THROWS(buildFrame('P', 'G', 'w', "ABCD", "00"));
    CHECK_THROWS(buildFrame('P', 'G', 'w', "ABC", std::string(0x10000, 'x')));
}

TEST_CASE(parsesRecordedDevicePackets) {
    const auto gac = parseExact("#tpGPCrGACF3ADFCD8FEAC30");
    CHECK(gac && gac->src == 'G' && gac->dst == 'P' && gac->rw == 'r');
    CHECK(gac && gac->id == "GAC" && gac->data == "F3ADFCD8FEAC");
    const auto tmp = parseExact("#tPDP16TMP13C7500FC004BE00E700F29E");
    CHECK(tmp && tmp->rw == kNoRw && tmp->id == "TMP" && tmp->data.size() == 22);
    CHECK_EQ(buildFrame('D', 'P', kNoRw, "TMP", tmp->data), std::string("#tPDP16TMP13C7500FC004BE00E700F29E"));
    CHECK(parseExact("#tpMP3rZMP142D7"));
    CHECK(parseExact("#tpMP4rZOMFF0F42"));
}

TEST_CASE(rejectsEveryTruncation) {
    for (const std::string good : {"#tpGPCrGACF3ADFCD8FEAC30", "#tPDP16TMP13C7500FC004BE00E700F29E"}) {
        for (std::size_t n = 0; n < good.size(); ++n) {
            CHECK(!parseExact(good.substr(0, n)));
        }
    }
}

TEST_CASE(rejectsBadCrcAndBadLength) {
    CHECK(!parseExact("#TPPG2wPTZ0066"));
    CHECK(!parseExact("#TPPG2wPTZ0165"));
    CHECK(!parseExact("#tpMP3rZMP142d7"));                    // CRC phải viết hoa
    CHECK(!parseExact(test::packet("#tpPGZrGAC00")));         // độ dài không phải hex
    CHECK(!parseExact(test::packet("#tPPG-1rGAC00")));        // dấu trừ không phải hex
    CHECK(!parseExact(test::packet("#TpPGFFFFrGAC00")));      // khai nhiều hơn số byte có
    CHECK(!parseExact(test::packet("#tpPGFrGAC00")));
    CHECK(!parseExact(test::packet("#XXPG2wPTZ00")));         // header lạ
    CHECK(!parseExact("no packet here at all"));
    CHECK(!parseExact(""));
    CHECK(!parseExact("#"));
}

TEST_CASE(skipsLeadingAndTrailingNoise) {
    const auto frame = parseExact("\r\n\x01#TPPG2wPTZ0065\r\n");
    CHECK(frame && frame->id == "PTZ" && frame->data == "00");
}

TEST_CASE(survivesRandomAndMutatedInput) {
    std::mt19937 random(12345);
    const std::string seeds[] = {"#tPDP16TMP13C7500FC004BE00E700F29E", "#TpPD0100wABC", "#tpGPCrGIA"};
    for (int i = 0; i < 20000; ++i) {
        std::string bytes = seeds[i % 3].substr(0, random() % (seeds[i % 3].size() + 1));
        for (int flips = static_cast<int>(random() % 4); flips > 0 && !bytes.empty(); --flips) {
            bytes[random() % bytes.size()] = static_cast<char>(random() % 256);
        }
        const auto frame = parseExact(bytes);
        CHECK(!frame || frame->data.size() < bytes.size());
    }
}
