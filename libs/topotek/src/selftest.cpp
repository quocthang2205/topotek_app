#include "topotek/selftest.h"

#include <cmath>
#include <stdexcept>

#include "topotek/codec.h"

namespace topotek {
namespace {

bool near(double a, double b) {
    return std::fabs(a - b) < 1e-9;
}

bool attitudeIs(std::string_view packet, const char* id, double yaw, double pitch, double roll) {
    const auto frame = parseFrame(packet);
    if (!frame || frame->id != id) {
        return false;
    }
    const auto a = decodeAttitude(frame->data);
    return a && near(a->yaw, yaw) && near(a->pitch, pitch) && near(a->roll, roll);
}

bool thermalMatches() {
    const auto frame = parseFrame("#tPDP16TMP13C7500FC004BE00E700F29E");
    const auto t = frame ? decodeThermal(frame->data) : std::nullopt;
    return t && near(t->maxC, 25.2) && t->maxX == 316 && t->maxY == 117 && near(t->minC, 23.1) &&
           t->minX == 4 && t->minY == 190 && near(t->centerC, 24.2);
}

}  // namespace

std::vector<SelfTestCase> runSelfTest() {
    std::vector<SelfTestCase> cases;
    const auto check = [&](const char* name, bool passed) { cases.push_back({name, passed}); };
    const auto frame = [](char src, char dst, char rw, const char* id, std::string_view data) {
        return buildFrame(src, dst, rw, id, data);
    };

    check("PTZ stop", frame('P', 'G', 'w', "PTZ", "00") == "#TPPG2wPTZ0065");
    check("REC", frame('U', 'D', 'w', "REC", "0A") == "#TPUD2wREC0A54");
    check("GSY", frame('U', 'G', 'w', "GSY", "E2") == "#TPUG2wGSYE276");
    check("GAY", frame('U', 'G', 'w', "GAY", "EF0732") == "#tpUG6wGAYEF073288");
    check("GIY", frame('U', 'G', 'w', "GIY", "EF0732") == "#tpUG6wGIYEF073290");
    check("GIC query", frame('U', 'G', 'r', "GIC", "00") == "#TPUG2rGIC003A");
    check("GAC query", frame('U', 'G', 'r', "GAC", "00") == "#TPUG2rGAC0032");
    check("ZFP", frame('U', 'M', 'w', "ZFP", "FFB40032") == "#tpUM8wZFPFFB400320F");
    check("MUL", frame('U', 'M', 'w', "MUL", "0123") == "#tpUM4wMUL012308");
    check("DZM", frame('P', 'D', 'w', "DZM", "20F140") == "#tpPD6wDZM20F14070");

    const std::string gps("#tpUDEwGPS\x0E\x01\x18\x62\xA5\x47\x80\xAC\xFD\x11\xF4\x01\x00\x00" "EA", 26);
    check("GPS binary", frame('U', 'D', 'w', "GPS", encodeGps({2.70, 120.2020888, 30.1837440, 0.5})) == gps);
    const std::string uav("#tpPDAwUAV\x02\xD1\xF0\x05\xF8\xF3\xBA\x22\x10\x27" "05", 22);
    check("UAV binary", frame('P', 'D', 'w', "UAV", encodeUav({-120.30, 15.20, -30.80, 88.90, 100.0})) == uav);

    bool rejected = false;
    try {
        encodeS8(120);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check("reject speed > 99", rejected);
    check("angle -50", encodeAngle(-50) == "EC78");
    check("angle -43.45", encodeAngle(-43.45) == "EF07");
    check("recorded GAC", attitudeIs("#tpGPCrGACF3ADFCD8FEAC30", "GAC", -31.55, -8.08, -3.4));
    check("recorded GIA", attitudeIs("#tpGPCrGIAF3B6FC170000C6", "GIA", -31.46, -10.01, 0.0));
    check("recorded TMP", thermalMatches());
    const auto zmp = parseFrame("#tpMP3rZMP142D7");
    check("recorded ZMP", zmp && zmp->id == "ZMP" && zmp->data == "142");
    const auto zom = parseFrame("#tpMP4rZOMFF0F42");
    check("recorded ZOM", zom && zom->id == "ZOM" && decodeS16(zom->data) == -241);
    return cases;
}

}  // namespace topotek
