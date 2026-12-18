// Định dạng in (k=v, JSON), -v, --log, biến môi trường.
#include <cctype>
#include <fstream>

#include "cli_runner.h"
#include "output.h"
#include "test_support.h"

namespace {

using test::CliProcess;
using test::CliRig;

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

TEST_CASE(jsonValuesAreEscaped) {
    cli::Value value = cli::Value::object();
    value.add("a\"b", std::string("x\\\"\n\t\x01\xFF", 7)).add("n", cli::Value()).add("f", 10.0);
    CHECK_EQ(value.json(),
             std::string(R"({"a\"b": "x\\\"\n\t\u0001\u00FF", "n": null, "f": 10.0})"));
    CHECK_EQ(cli::printablePacket(std::string("a\\\x00", 3)), std::string("a\\\\\\x00"));
}

TEST_CASE(textOutputFollowsThePythonTool) {
    CliRig rig;
    CHECK_EQ(rig.run({"zoompos"}).out, std::string("zoom_pos=-241\n"));
    CHECK_EQ(rig.run({"attitude"}).out,
             std::string("gyro={'yaw': 0.0, 'pitch': 0.0, 'roll': 0.0} "
                         "enc={'yaw': 0.0, 'pitch': 0.0, 'roll': 0.0}\n"));
    CHECK_EQ(rig.run({"lrf", "--wait", "0.3"}).out,
             std::string("distance_m=123.4 lon=E11312.3456 lat=N2230.1234\n"));
    CHECK_EQ(rig.run({"rotate", "180"}).out, std::string("rot=00\n"));
    CHECK_EQ(rig.run({"rec", "off"}).out, std::string("recording=False file_id=1\n"));
}

TEST_CASE(jsonOutput) {
    CliRig rig;
    CHECK_EQ(rig.run({"--json", "zoompos"}).out, std::string("{\"zoom_pos\": -241}\n"));
    const auto info = rig.run({"info", "--json"});
    CHECK_EQ(info.code, 0);
    CHECK(contains(info.out, "\"vsn_D\": \"123\""));
    CHECK(contains(info.out, "\"sd\": {\"card_present\": true, \"free_mb\": 4096, \"total_mb\": 59392}}"));
    const auto watch = rig.run({"watch", "0.3"});
    CHECK(contains(watch.out, "\"kind\": \"gyro\""));
    CHECK(contains(watch.out, "\"kind\": \"enc\""));
    const auto bench = rig.run({"--json", "bench", "--n", "1"});
    CHECK(contains(bench.out, "{\"target\": [10.0, 10.0], \"yaw_err\": 0.0, \"pitch_err\": 0.0"));
    CHECK(contains(bench.out, "\"n\": 1, \"yaw_mean\": 0.0"));
    const auto dry = rig.run({"--dry-run", "--json", "home"});
    CHECK(contains(dry.out, "{\"tx\": \"#TPPG2wPTZ05"));
    CHECK(contains(dry.out, "\"hex\": \"23545050473277"));
}

TEST_CASE(verboseAndLogKeepRawPackets) {
    CliRig rig;
    const std::string path = "cli-packets-" + std::to_string(::getpid()) + ".log";
    std::remove(path.c_str());
    const auto result = rig.run({"-v", "--log", path, "home"});
    CHECK_EQ(result.code, 0);
    CHECK(contains(result.err, "-> #TPPG2wPTZ05"));
    CHECK(contains(result.err, "<- #TPGP2wPTZ05"));
    std::ifstream file(path);
    std::string line;
    CHECK(static_cast<bool>(std::getline(file, line)));
    // Chữ số thay bằng '0' để so khuôn thời gian.
    std::string shape = line.substr(0, 24);
    for (auto& c : shape) {
        c = std::isdigit(static_cast<unsigned char>(c)) ? '0' : c;
    }
    CHECK_EQ(shape, std::string("0000-00-00T00:00:00.000Z"));
    CHECK(contains(line, "Z -> #TPPG2wPTZ05"));
    CHECK_EQ(rig.run({"--dry-run", "--log", path, "home"}).code, 0);
    std::ifstream again(path);
    const std::string all{std::istreambuf_iterator<char>(again), std::istreambuf_iterator<char>()};
    CHECK(contains(all, "Z dry-run -> #TPPG2wPTZ05"));
    std::remove(path.c_str());
    CHECK_EQ(rig.run({"--log", "/nonexistent-dir/x.log", "home"}).code, 2);
}

TEST_CASE(environmentSetsTheAddress) {
    CliRig rig;
    // Không có --ip/--port: lấy từ KHT_IP, KHT_PORT mà CliProcess đặt.
    CliProcess process({"--local-port", "0", "zoompos"}, rig.fake.port());
    CHECK_EQ(process.wait().out, std::string("zoom_pos=-241\n"));
    CliProcess bad({"--local-port", "0", "stop"}, 0);  // KHT_PORT=0
    CHECK_EQ(bad.wait().code, 2);
}

}  // namespace
