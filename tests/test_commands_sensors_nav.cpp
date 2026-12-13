// Byte gửi ra: temps, trange, tpoint, lrf, gps, uav, gpstext, synctime, info, read, raw.
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <thread>

#include "responders.h"
#include "test_support.h"

using namespace topotek;
using test::Rig;

TEST_CASE(temperaturesListensWithoutSending) {
    Rig rig;
    std::thread push([&] {
        std::this_thread::sleep_for(Millis(30));
        rig.mock->push("#tPDP16TMP13C7500FC004BE00E700F29E");
    });
    const auto thermal = rig->temperatures(Millis(200));
    push.join();
    CHECK(thermal && thermal->maxC == 25.2 && thermal->centerC == 24.2);
    CHECK(rig->telemetry().thermal.has_value());
    CHECK_SENT(rig, );
}

TEST_CASE(temperatureRangeAndRegion) {
    Rig rig;
    rig->temperatureRange(false);
    rig->temperatureRange(true);
    CHECK_SENT(rig, "#TPPD2wTMR00", "#TPPD2wTMR01");
    test::answerReads(rig, {{"TMP", "32012000002530"}});
    CHECK_EQ(rig->temperatureRegion(320, 120).value_or(""), std::string("32012000002530"));
    CHECK_SENT(rig, "#tpPDArTMP3201200000");
    CHECK_THROWS(rig->temperatureRegion(1000, 0));
    CHECK_THROWS(rig->temperatureRegion(0, 0, 100, 0));
    CHECK_SENT(rig, );
}

TEST_CASE(laserRangeIgnoresIdlePackets) {
    Rig rig;
    test::answerWrite(rig, "LRF",
                      {test::packet("#tpEP7wLRF00000.0"), test::packet("#tpEP7wLRF00123.4"),
                       test::packet("#tpDPBwLONE00000.0000"), test::packet("#tpDPBwLONE11312.3456"),
                       test::packet("#tpDPAwLATN2230.1234")});
    const auto result = rig->lrf(LrfMode::Single, Millis(100));
    CHECK(result.sent && result.distanceM == 123.4 && result.status.empty());
    CHECK(result.lon == std::string("E11312.3456") && result.lat == std::string("N2230.1234"));
    CHECK(rig->telemetry().distanceM.has_value());
    CHECK_SENT(rig, "#TPPE2wLRF02");
}

TEST_CASE(laserReportsNoMeasurement) {
    Rig rig;
    test::answerWrite(rig, "LRF", {test::packet("#tpEP7wLRFERR.---")});
    const auto result = rig->lrf(LrfMode::Enable, Millis(50));
    CHECK(!result.distanceM && result.status == "no valid measurement (ERR)");
    rig->lrf(LrfMode::Continuous, Millis(0));
    rig->lrf(LrfMode::Stop, Millis(0));
    CHECK_SENT(rig, "#TPPE2wLRF01", "#TPPE2wLRF03", "#TPPE2wLRF00", "#TPPE2wLRF00", "#TPPE2wLRF00");
}

// Echo của lệnh ghi (data "01".."03") không có dấu chấm, không được coi là số mét.
TEST_CASE(laserIgnoresCommandEcho) {
    Rig rig;
    test::answerWrite(rig, "LRF", {test::packet("#TPEP2wLRF02"), test::packet("#tpEP7wLRFERR.---")});
    const auto failed = rig->lrf(LrfMode::Single, Millis(100));
    CHECK(!failed.distanceM);
    CHECK_EQ(failed.status, std::string("no valid measurement (ERR)"));
    CHECK(!rig->telemetry().distanceM.has_value());

    test::answerWrite(rig, "LRF", {test::packet("#TPEP2wLRF03")});
    const auto echoOnly = rig->lrf(LrfMode::Continuous, Millis(100));
    CHECK(!echoOnly.distanceM);
    CHECK_EQ(echoOnly.status, std::string("no valid measurement"));
    CHECK(!rig->telemetry().distanceM.has_value());
}

TEST_CASE(binaryNavigationPackets) {
    Rig rig;
    rig->feedGps({2.70, 120.2020888, 30.1837440, 0.5});
    rig->feedUav({-120.30, 15.20, -30.80, 88.90, 100.0});
    CHECK_SENT(rig, std::string("#tpPDEwGPS\x0E\x01\x18\x62\xA5\x47\x80\xAC\xFD\x11\xF4\x01\x00\x00", 24),
               std::string("#tpPDAwUAV\x02\xD1\xF0\x05\xF8\xF3\xBA\x22\x10\x27", 20));
}

TEST_CASE(textNavigationPackets) {
    Rig rig;
    CHECK(rig->feedGpsText(120.2, 30.5, 12.34, -90));
    CHECK_SENT(rig, "#tpPDBwLONE12012.0000", "#tpPDAwLATN3030.0000", "#tpPD4wALT12.3",
               "#tpPD5wAZI270.0");
    CHECK_THROWS(rig->feedGpsText(120.2, 91, 0, 0));
    CHECK_THROWS(rig->feedGpsText(120.2, 30, 1e30, 0));
    CHECK_THROWS(rig->feedGpsText(120.2, 30, 0, std::nan("")));
    CHECK_SENT(rig, );
}

TEST_CASE(timeSync) {
    ::setenv("TZ", "UTC-7", 1);  // cú pháp POSIX: giờ địa phương = UTC+7
    ::tzset();
    Rig rig;
    const std::time_t fixed = 1797089765;  // 2026-12-12 15:36:05 UTC
    rig->syncTimeUtc(fixed);
    rig->syncTimeLocal(fixed);
    CHECK_SENT(rig, "#tpPDCwUTC153605121226", "#tpPDEwTIM20261212223605");
}

TEST_CASE(infoReadsEveryValue) {
    Rig rig;
    test::answerReads(rig, {{"VSN", "123"}, {"VER", "SN1"}, {"ROT", "00"}, {"VID", "11"}, {"BIT", "K0"},
                            {"PIP", "00"}, {"IMG", "00"}, {"DZM", "0A14"}, {"DFG", "000"},
                            {"MUL", "0010"}, {"ZOM", "0000"}, {"FOC", "0000"}, {"GMS", "01"},
                            {"GAA", "00"}, {"GIA", "00"}, {"REC", "00"}, {"SDC", "00400"}});
    const auto info = rig->info();
    CHECK_EQ(info.entries.size(), std::size_t{17});
    for (const auto& [key, value] : info.entries) {
        if (!value) {
            test::fail(__FILE__, __LINE__, "no value for " + key);
        }
    }
    CHECK(info.sd.freeMb == 1024 && info.sd.totalMb == 1024);
    CHECK_SENT(rig, "#TPPD2rVSN00", "#TPPM2rVSN00", "#TPPG2rVER00", "#TPPD2rROT00", "#TPPD2rVID00",
               "#TPPD2rBIT00", "#TPPD2rPIP00", "#TPPD2rIMG00", "#TPPD2rDZM00", "#TPPD2rDFG00",
               "#TPPM2rMUL00", "#TPPM2rZOM00", "#TPPM2rFOC00", "#TPPG2rGMS00", "#TPPG2rGAA00",
               "#TPPG2rGIA00", "#TPPD2rREC00", "#TPPD2rSDC00", "#TPPD2rSDC01");
}

TEST_CASE(genericReadAndRaw) {
    Rig rig;
    test::answerReads(rig, {{"ROT", "02"}});
    CHECK_EQ(rig->read('D', "ROT").value_or(""), std::string("02"));
    CHECK(rig->raw("D2wMNU01"));
    CHECK_SENT(rig, "#TPPD2rROT00", "#TPPD2wMNU01");
    CHECK_THROWS(rig->read('X', "ROT"));
    CHECK_THROWS(rig->read('D', "RO"));
    CHECK_THROWS(rig->read('D', "ROT", "\n"));
    CHECK_THROWS(rig->raw(""));
    CHECK_THROWS(rig->raw("D2w\r\n"));
    CHECK_THROWS(rig->raw(std::string(1025, 'A')));
    CHECK_SENT(rig, );
}
