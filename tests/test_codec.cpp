#include <clocale>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "test_support.h"
#include "topotek/codec.h"
#include "topotek/selftest.h"

using namespace topotek;

TEST_CASE(selftestPasses) {
    const auto cases = runSelfTest();
    CHECK(cases.size() >= 20);
    for (const auto& testCase : cases) {
        if (!testCase.passed) {
            test::fail(__FILE__, __LINE__, "selftest failed: " + testCase.name);
        }
    }
}

TEST_CASE(anglesEncodeAndRejectOutOfRange) {
    CHECK_EQ(encodeAngle(0), std::string("0000"));
    CHECK_EQ(encodeAngle(-50), std::string("EC78"));
    CHECK_EQ(encodeAngle(-43.45), std::string("EF07"));
    CHECK_EQ(encodeAngle(327.67), std::string("7FFF"));
    CHECK_EQ(encodeAngle(-327.68), std::string("8000"));
    CHECK_THROWS(encodeAngle(327.68));
    CHECK_THROWS(encodeAngle(-327.69));
    CHECK_THROWS(encodeAngle(1e300));
    CHECK_THROWS(encodeAngle(std::nan("")));
    CHECK_THROWS(encodeAngle(std::numeric_limits<double>::infinity()));
}

TEST_CASE(speedEncodesSigned) {
    CHECK_EQ(encodeS8(-30), std::string("E2"));
    CHECK_EQ(encodeS8(99), std::string("63"));
    CHECK_EQ(encodeS8(-99), std::string("9D"));
    CHECK_THROWS(encodeS8(100));
    CHECK_THROWS(encodeS8(-100));
}

TEST_CASE(decodersRejectShortOrNonHex) {
    CHECK_EQ(decodeS16("FF0F").value_or(0), -241);
    CHECK(!decodeS16("FF0"));
    CHECK(!decodeS16("-001"));
    CHECK(!decodeAttitude("F3ADFCD8FEA"));
    CHECK(!decodeAttitude("F3ADFCD8FEAZ"));
    CHECK(!decodeThermal("13C7500FC004BE00E700F"));
    CHECK(!decodeThermal("13C7500FC004BE00E700FZ"));
}

TEST_CASE(thermalDecodesRecordedPacket) {
    const auto t = decodeThermal("13C7500FC004BE00E700F2");
    CHECK(t.has_value());
    CHECK(t && t->maxC == 25.2 && t->maxX == 316 && t->maxY == 117);
    CHECK(t && t->minC == 23.1 && t->minX == 4 && t->minY == 190 && t->centerC == 24.2);
}

TEST_CASE(navigationBinaryMatchesDocumentBytes) {
    const std::string gps("\x0E\x01\x18\x62\xA5\x47\x80\xAC\xFD\x11\xF4\x01\x00\x00", 14);
    CHECK_EQ(encodeGps({2.70, 120.2020888, 30.1837440, 0.5}), gps);
    const std::string uav("\x02\xD1\xF0\x05\xF8\xF3\xBA\x22\x10\x27", 10);
    CHECK_EQ(encodeUav({-120.30, 15.20, -30.80, 88.90, 100.0}), uav);
}

TEST_CASE(navigationRejectsOutOfRange) {
    CHECK_THROWS(encodeGps({350, 0, 0, 0}));  // heading không vừa s16 0.01 độ
    CHECK_THROWS(encodeGps({0, 181, 0, 0}));
    CHECK_THROWS(encodeGps({0, 0, 91, 0}));
    CHECK_THROWS(encodeGps({0, 0, 0, 3e6}));
    CHECK_THROWS(encodeGps({0, std::nan(""), 0, 0}));
    CHECK_THROWS(encodeUav({0, 0, 0, -1, 0}));
    CHECK_THROWS(encodeUav({0, 0, 0, 0, 656}));
}

TEST_CASE(textFormattingIgnoresLocale) {
    // Qt đặt locale theo hệ thống; dấu phẩy thập phân sẽ làm hỏng gói gửi đi.
    const char* locale = std::setlocale(LC_ALL, "vi_VN.UTF-8");
    if (locale == nullptr) {
        std::cout << "note: vi_VN.UTF-8 locale not installed, checked in C locale only\n";
    }
    CHECK_EQ(formatFixed(12.34, 1, 0), std::string("12.3"));
    CHECK_EQ(formatFixed(5.5, 4, 7), std::string("05.5000"));
    CHECK_EQ(formatFixed(-5.0, 1, 5), std::string("-05.0"));
    CHECK_EQ(formatLongitude(120.2), std::string("E12012.0000"));
    CHECK_EQ(formatLongitude(-0.5), std::string("W00030.0000"));
    CHECK_EQ(formatLatitude(30.5), std::string("N3030.0000"));
    CHECK_EQ(formatLatitude(-9.25), std::string("S0915.0000"));
    CHECK_EQ(formatLatitude(10.999999999), std::string("N1100.0000"));  // không ra 60 phút
    std::setlocale(LC_ALL, "C");
    CHECK_THROWS(formatLongitude(180.1));
    CHECK_THROWS(formatLatitude(std::nan("")));
}

TEST_CASE(attitudeFromFrameMapsIdToMode) {
    const auto gyro = attitudeFromFrame({'G', 'P', 'r', "GIA", "F3B6FC170000"});
    CHECK(gyro && gyro->mode == AngleMode::Gyro && gyro->attitude.pitch == -10.01);
    const auto encoder = attitudeFromFrame({'G', 'P', 'r', "GAC", "F3ADFCD8FEAC"});
    CHECK(encoder && encoder->mode == AngleMode::Encoder);
    CHECK(!attitudeFromFrame({'G', 'P', 'w', "GIA", "01"}));
    CHECK(!attitudeFromFrame({'G', 'P', 'r', "ZOM", "F3ADFCD8FEAC"}));
}
