// Gói nào được coi là trả lời của câu hỏi: bản lặp đến muộn của phản hồi cũ và echo của lệnh ghi thì không.
#include <thread>
#include <vector>

#include "mock_transport.h"
#include "test_support.h"

using namespace topotek;
using test::Rig;

namespace {

// Cửa sổ lớn hơn hẳn độ trễ bản lặp để test không phụ thuộc lịch chạy của máy.
constexpr Millis kWindow{300};
constexpr Millis kDuplicateGap{50};
constexpr Millis kReplyDelay{150};

GimbalOptions wideWindow() {
    GimbalOptions options;
    options.duplicateWindow = kWindow;
    return options;
}

std::string gac(double yaw) {
    return buildFrame('G', 'P', 'r', "GAC", encodeAngle(yaw) + encodeAngle(0) + encodeAngle(0));
}

// Bơm gói vào sau một khoảng trễ, như gói đến muộn trên mạng.
struct Later {
    std::vector<std::thread> threads;
    void push(const std::shared_ptr<test::MockState>& mock, Millis delay, const std::string& packet) {
        threads.emplace_back([mock, delay, packet] {
            std::this_thread::sleep_for(delay);
            mock->push(packet);
        });
    }
    ~Later() {
        for (auto& thread : threads) {
            thread.join();
        }
    }
};

double yawOf(const std::optional<Attitude>& value) {
    return value ? value->yaw : -999.0;
}

}  // namespace

TEST_CASE(lateDuplicateDoesNotAnswerTheRepeatedQuery) {
    Rig rig(wideWindow());
    Later later;
    int requests = 0;
    rig.mock->respond = [&](const std::string&) -> std::vector<std::string> {
        if (++requests == 1) {
            later.push(rig.mock, kDuplicateGap, gac(-20));
            return {gac(-20)};
        }
        later.push(rig.mock, kReplyDelay, gac(10));
        return {};
    };
    CHECK_EQ(yawOf(rig->attitude(AngleMode::Encoder, Millis(2000))), -20.0);
    CHECK_EQ(yawOf(rig->attitude(AngleMode::Encoder, Millis(2000))), 10.0);
}

// Có gói khác chen giữa hai bản thì bộ lọc "giống gói trước" không còn bắt được bản lặp.
TEST_CASE(lateDuplicateAfterAnotherPacketDoesNotAnswerTheRepeatedQuery) {
    Rig rig(wideWindow());
    Later later;
    int requests = 0;
    rig.mock->respond = [&](const std::string&) -> std::vector<std::string> {
        if (++requests == 1) {
            later.push(rig.mock, kDuplicateGap, gac(-20));
            return {gac(-20), test::packet("#tpDPBwLONE00000.0000")};
        }
        later.push(rig.mock, kReplyDelay, gac(10));
        return {};
    };
    CHECK_EQ(yawOf(rig->attitude(AngleMode::Encoder, Millis(2000))), -20.0);
    CHECK_EQ(yawOf(rig->attitude(AngleMode::Encoder, Millis(2000))), 10.0);
}

TEST_CASE(lateDuplicateDoesNotAnswerAfterAQueryOfAnotherId) {
    Rig rig(wideWindow());
    Later later;
    int requests = 0;
    rig.mock->respond = [&](const std::string&) -> std::vector<std::string> {
        ++requests;
        if (requests == 1) {
            later.push(rig.mock, kDuplicateGap, gac(-20));
            return {gac(-20)};
        }
        if (requests == 2) {
            return {test::packet("#tpMP4rZOM0001")};
        }
        later.push(rig.mock, kReplyDelay, gac(10));
        return {};
    };
    CHECK_EQ(yawOf(rig->attitude(AngleMode::Encoder, Millis(2000))), -20.0);
    CHECK_EQ(rig->zoomPosition().value_or(0), 1);
    CHECK_EQ(yawOf(rig->attitude(AngleMode::Encoder, Millis(2000))), 10.0);
}

TEST_CASE(lostRepeatedQueryTimesOutInsteadOfReusingTheDuplicate) {
    Rig rig(wideWindow());
    Later later;
    int requests = 0;
    rig.mock->respond = [&](const std::string&) -> std::vector<std::string> {
        if (++requests == 1) {
            later.push(rig.mock, kDuplicateGap, gac(-20));
            return {gac(-20)};
        }
        return {};
    };
    CHECK_EQ(yawOf(rig->attitude(AngleMode::Encoder, Millis(400))), -20.0);
    CHECK(!rig->attitude(AngleMode::Encoder, Millis(400)));
}

TEST_CASE(readBackIgnoresEchoOfOurOwnWrite) {
    Rig rig;
    CHECK(rig->motor(false));
    // Echo nguyên văn (đường nối vòng) và bản đảo địa chỉ (gói xác nhận) của chính lệnh ghi.
    const auto echoes = test::packets({"#TPPG2wGMS00", "#TPGP2wGMS00"});
    rig.mock->respond = [&](const std::string&) { return echoes; };
    CHECK(!rig->read('G', "GMS", "00", Millis(100)));
    rig.mock->respond = [&](const std::string&) {
        auto replies = echoes;
        replies.push_back(test::packet("#tpGP2rGMS01"));
        return replies;
    };
    CHECK_EQ(rig->read('G', "GMS", "00", Millis(500)).value_or(""), std::string("01"));
}

// Gói chụp từ máy thật: câu đọc SDC được trả với rw = 'w'.
TEST_CASE(writeStyleReplyIsStillAValueForAnIdNeverWritten) {
    Rig rig;
    CHECK(rig->motor(false));
    rig.mock->respond = [](const std::string&) {
        return std::vector<std::string>{"#tpDP5wSDCNNNNNA7"};
    };
    CHECK_EQ(rig->read('D', "SDC", "00", Millis(500)).value_or(""), std::string("NNNNN"));
}
