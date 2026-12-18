// Một ca cho mỗi lệnh con. Gói mong đợi dựng tay theo main()/build() của kht30b.py
// (dst, r/w, ID, data); chỗ khác Python là do thư viện: lệnh dừng gửi 3 lần, đọc lại sau khi ghi.
#pragma once

#include <string>
#include <vector>

#include "topotek/codec.h"
#include "topotek/packet.h"

namespace test {

struct CliCase {
    std::vector<std::string> args;
    std::vector<std::string> dry;   // gói --dry-run in ra; phần tử kết thúc '*' so theo tiền tố
    std::vector<std::string> real;  // rỗng: giống dry
};

using Packets = std::vector<std::string>;

inline std::string w(char dst, const std::string& id, const std::string& data) {
    return topotek::buildFrame('P', dst, 'w', id, data);
}
inline std::string r(char dst, const std::string& id, const std::string& data = "00") {
    return topotek::buildFrame('P', dst, 'r', id, data);
}
inline Packets join(std::initializer_list<Packets> parts) {
    Packets all;
    for (const auto& part : parts) {
        all.insert(all.end(), part.begin(), part.end());
    }
    return all;
}
inline Packets thrice(const std::string& packet) {
    return {packet, packet, packet};
}

inline std::vector<CliCase> cliCases() {
    const std::string gyro = r('G', "GIC");
    const std::string encoder = r('G', "GAC");
    const std::string ptzStop = w('G', "PTZ", "00");
    const std::string home = w('G', "PTZ", "05");
    const std::string benchGoto = w('G', "GIM", "03E81E03E81E");
    std::string raw = "#TPPD2wMNU01";
    raw += topotek::checksum(raw);
    Packets info;
    for (const auto& [dst, id] : std::vector<std::pair<char, const char*>>{
             {'D', "VSN"}, {'M', "VSN"}, {'G', "VER"}, {'D', "ROT"}, {'D', "VID"}, {'D', "BIT"},
             {'D', "PIP"}, {'D', "IMG"}, {'D', "DZM"}, {'D', "DFG"}, {'M', "MUL"}, {'M', "ZOM"},
             {'M', "FOC"}, {'G', "GMS"}, {'G', "GAA"}, {'G', "GIA"}, {'D', "REC"}}) {
        info.push_back(r(dst, id));
    }
    info.push_back(r('D', "SDC", "00"));
    info.push_back(r('D', "SDC", "01"));

    return {
        {{"selftest"}, {}, {}},
        {{"attitude"}, join({thrice(gyro), thrice(encoder)}), {gyro, encoder}},
        {{"temps"}, {}, {}},
        {{"watch", "0.3"},
         join({{w('G', "GIA", "01"), w('G', "GAA", "01")}, thrice(w('G', "GIA", "00")),
               thrice(w('G', "GAA", "00"))}), {}},
        {{"stop"}, thrice(ptzStop), {}},
        {{"home"}, {home}, {}},
        {{"down90"}, {w('G', "PTZ", "0A")}, {}},
        {{"goto", "10", "20", "--wait"}, {w('G', "GIM", "03E81E07D01E")},
         {w('G', "GIM", "03E81E07D01E"), gyro}},
        {{"yaw", "-15.5"}, {w('G', "GIY", "F9F21E")}, {}},
        {{"pitch", "5", "--speed", "10", "--mode", "enc"}, {w('G', "GAP", "01F40A")}, {}},
        {{"rate", "20", "-5", "0.1"}, join({{w('G', "GSM", "14FB")}, thrice(ptzStop)}), {}},
        {{"jog", "left", "0.1"}, join({{w('G', "PTZ", "03")}, thrice(ptzStop)}), {}},
        {{"motor", "on"}, {w('G', "GMS", "01"), r('G', "GMS")}, {}},
        {{"zoom", "in", "0.1"},
         join({{w('M', "ZMC", "02")}, thrice(w('M', "ZMC", "00")), {r('M', "ZOM")}}), {}},
        {{"focus", "near", "0.1"},
         join({{w('M', "FCC", "01")}, thrice(w('M', "FCC", "00")), {r('M', "FOC")}}), {}},
        {{"zoompos"}, {r('M', "ZOM")}, {}},
        {{"mag"}, {r('M', "ZMP")}, {}},
        {{"dzoom", "0", "2.0"}, {w('D', "DZM", "00F020"), r('D', "DZM")}, {}},
        {{"pip"}, {w('D', "PIP", "0A"), r('D', "PIP")}, {}},
        {{"palette", "03"}, {w('D', "IMG", "03"), r('D', "IMG")}, {}},
        {{"day"}, {w('D', "IRC", "00")}, {}},
        {{"night"}, {w('D', "IRC", "01")}, {}},
        {{"iso", "400"}, {w('D', "ISO", "03")}, {}},
        {{"rec", "on"}, {r('D', "SDC", "00"), r('D', "SDC", "01"), w('D', "REC", "01"), r('D', "REC")},
         {r('D', "SDC", "00"), r('D', "SDC", "01"), w('D', "REC", "01")}},
        {{"snap"}, {r('D', "SDC", "00"), r('D', "SDC", "01"), w('D', "CAP", "01")}, {}},
        {{"rotate", "180"}, {w('D', "ROT", "02"), r('D', "ROT")}, {}},
        {{"res", "2", "1"}, {w('D', "VID", "21"), r('D', "VID")}, {}},
        {{"bitrate", "2000"}, {w('D', "BIT", "K02000"), r('D', "BIT")}, {}},
        {{"codec", "1", "h265"}, {w('D', "ENT", "11")}, {}},
        {{"sd"}, {r('D', "SDC", "00"), r('D', "SDC", "01")}, {}},
        {{"lrf", "--wait", "0.2"}, {w('E', "LRF", "02")}, {}},
        {{"gps", "2.7", "120.2020888", "30.183744", "0.5"},
         {w('D', "GPS", topotek::encodeGps({2.7, 120.2020888, 30.183744, 0.5}))}, {}},
        {{"uav", "-120.3", "15.2", "-30.8", "88.9", "100"},
         {w('D', "UAV", topotek::encodeUav({-120.3, 15.2, -30.8, 88.9, 100.0}))}, {}},
        {{"synctime"}, {"#tpPDCwUTC*"}, {}},
        {{"ymode", "lock"}, {w('G', "PTZ", "06")}, {}},
        {{"calibrate", "--yes"}, {w('G', "PTZ", "09")}, {}},
        {{"info"}, info, {}},
        {{"read", "D", "ROT"}, {r('D', "ROT")}, {}},
        {{"focuspos"}, {r('M', "FOC")}, {}},
        {{"zfp", "100"}, {w('M', "ZFP", "0064NNNN"), r('M', "ZOM"), r('M', "FOC")}, {}},
        {{"aperture", "more", "0.1"}, join({{w('M', "APC", "02")}, thrice(w('M', "APC", "00"))}), {}},
        {{"fog", "manual", "128"}, {w('D', "DFG", "280"), r('D', "DFG")}, {}},
        {{"trange", "2"}, {w('D', "TMR", "01")}, {}},
        {{"tpoint", "10", "20"}, {r('D', "TMP", "0100200000")}, {}},
        {{"gpstext", "120.5", "-30.25", "100", "370"},
         {w('D', "LON", "E12030.0000"), w('D', "LAT", "S3015.0000"), w('D', "ALT", "100.0"),
          w('D', "AZI", "010.0")}, {}},
        {{"bench", "--n", "1"}, join({{home, benchGoto}, thrice(gyro), {home}}),
         {home, benchGoto, gyro, gyro, home}},
        {{"raw", "D2wMNU01"}, {raw}, {}},
    };
}

}  // namespace test
