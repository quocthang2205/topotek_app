// Phát lại gói chụp từ gimbal thật (chỉ lệnh đọc, UDP, src P) qua MockTransport. File log là bằng chứng
// gốc nên chỉ đọc, không chép gói vào test.
#include <cmath>
#include <deque>
#include <fstream>
#include <map>

#include "mock_transport.h"
#include "test_support.h"

using namespace topotek;
using test::Rig;

namespace {

constexpr Millis kShort{100};  // MUL và VSN(M) không trả lời nên mỗi câu này chờ hết timeout

struct Exchange {
    std::string request;
    std::string reply;  // rỗng: máy không trả lời
};

std::vector<Exchange> capture() {
    std::ifstream file(TOPOTEK_SOURCE_DIR "/docs/hardware/2026-12-13-attitude-info-udp.log");
    std::vector<Exchange> out;
    std::string time, arrow, bytes;
    while (file >> time >> arrow >> bytes) {
        if (arrow == "->") {
            out.push_back({bytes, ""});
        } else if (arrow == "<-" && !out.empty()) {
            out.back().reply = bytes;
        }
    }
    if (out.empty()) {
        throw std::runtime_error("cannot read the hardware capture");
    }
    return out;
}

// Mỗi câu hỏi được trả đúng như máy đã trả, theo thứ tự xuất hiện trong log.
void replay(Rig& rig) {
    auto replies = std::make_shared<std::map<std::string, std::deque<std::string>>>();
    for (const auto& exchange : capture()) {
        (*replies)[exchange.request].push_back(exchange.reply);
    }
    std::lock_guard<std::mutex> lock(rig.mock->mutex);
    rig.mock->respond = [replies](const std::string& sent) -> std::vector<std::string> {
        auto& queue = (*replies)[sent];
        if (queue.empty()) {
            return {};
        }
        const std::string reply = queue.front();
        if (queue.size() > 1) {
            queue.pop_front();
        }
        return reply.empty() ? std::vector<std::string>{} : std::vector<std::string>{reply};
    };
}

std::string entry(const InfoResult& result, const std::string& key) {
    for (const auto& [name, data] : result.entries) {
        if (name == key) {
            return data.value_or("<none>");
        }
    }
    return "<missing key>";
}

bool near(double actual, double expected) {
    return std::fabs(actual - expected) < 1e-9;
}

void checkAttitude(const std::optional<Attitude>& value, double yaw, double pitch, double roll) {
    CHECK(value.has_value());
    if (value) {
        CHECK(near(value->yaw, yaw));
        CHECK(near(value->pitch, pitch));
        CHECK(near(value->roll, roll));
    }
}

}  // namespace

TEST_CASE(everyCapturedReplyPassesCrcAndLength) {
    int replies = 0;
    for (const auto& exchange : capture()) {
        if (!exchange.reply.empty()) {
            CHECK(parseFrame(exchange.reply).has_value());
            ++replies;
        }
    }
    CHECK_EQ(replies, 21);
}

TEST_CASE(capturedAttitudeRepliesDecode) {
    Rig rig;
    replay(rig);
    checkAttitude(rig->attitude(AngleMode::Gyro, kShort), 0.0, 0.0, 0.0);
    checkAttitude(rig->attitude(AngleMode::Encoder, kShort), -0.26, -0.26, 1.95);
    checkAttitude(rig->attitude(AngleMode::Gyro, kShort), 0.0, 31.35, -0.02);
    checkAttitude(rig->attitude(AngleMode::Encoder, kShort), 0.0, 30.69, 1.69);
}

TEST_CASE(capturedInfoReportsOnlyWhatTheDeviceAnswered) {
    Rig rig;
    replay(rig);
    const InfoResult result = rig->info(kShort);
    CHECK_EQ(entry(result, "vsn_D"), std::string("33k"));
    CHECK_EQ(entry(result, "vsn_M"), std::string("<none>"));
    CHECK_EQ(entry(result, "serial_G"), std::string("B0100424355097"));
    CHECK_EQ(entry(result, "rot"), std::string("02"));
    CHECK_EQ(entry(result, "vid"), std::string("00"));
    CHECK_EQ(entry(result, "bit"), std::string("12"));
    CHECK_EQ(entry(result, "pip"), std::string("01000303"));
    // Trả lời của IMG giống hệt câu hỏi nên không được coi là giá trị đọc được.
    CHECK_EQ(entry(result, "palette"), std::string("<none>"));
    CHECK_EQ(entry(result, "dzm"), std::string("0000"));
    CHECK_EQ(entry(result, "fog"), std::string("220"));
    CHECK_EQ(entry(result, "mul"), std::string("<none>"));
    CHECK_EQ(entry(result, "zom"), std::string("01FA"));
    CHECK_EQ(entry(result, "foc"), std::string("0038"));
    CHECK_EQ(entry(result, "motor"), std::string("01"));
    CHECK_EQ(entry(result, "gaa"), std::string("00"));
    CHECK_EQ(entry(result, "gia"), std::string("00"));
    CHECK_EQ(entry(result, "rec"), std::string("00"));
    CHECK(!result.sd.freeMb && !result.sd.totalMb);  // "NNNNN": không đọc được thẻ
}

TEST_CASE(capturedLensRepliesDecode) {
    Rig rig;
    replay(rig);
    CHECK_EQ(rig->zoomPosition().value_or(0), 506);
    CHECK_EQ(rig->focusPosition().value_or(0), 56);
}

// VSN của module D và M cùng ID: trả lời đến muộn của D không được ghi nhận là phiên bản của M.
TEST_CASE(replyFromAnotherModuleIsNotAccepted) {
    Rig rig;
    {
        std::lock_guard<std::mutex> lock(rig.mock->mutex);
        rig.mock->respond = [](const std::string&) {
            return std::vector<std::string>{"#tpDP3rVSN33k08"};
        };
    }
    CHECK(!rig->read('M', "VSN", "00", kShort));
    CHECK_EQ(rig->read('D', "VSN", "00", kShort).value_or(""), std::string("33k"));
}

// Máy không đổi chỗ địa chỉ nhưng trả dữ liệu khác câu hỏi thì vẫn là một phản hồi.
TEST_CASE(unswappedReplyWithDifferentDataIsStillAccepted) {
    Rig rig;
    {
        std::lock_guard<std::mutex> lock(rig.mock->mutex);
        rig.mock->respond = [](const std::string&) {
            return test::packets({"#TPPD2rIMG03"});
        };
    }
    CHECK_EQ(rig->read('D', "IMG", "00", kShort).value_or(""), std::string("03"));
}
