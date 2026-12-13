// CLI: tắt laser khi thoát, không coi gói bất kỳ hay echo là xác nhận, stderr nghẽn vẫn dừng được.
#include <fcntl.h>

#include <csignal>

#include "cli_runner.h"
#include "test_support.h"

namespace {

using test::CliProcess;
using test::CliRig;

// Ống đã đầy và không ai đọc: mọi lần ghi tiếp theo vào đó bị chặn.
struct FullPipe {
    int ends[2] = {-1, -1};
    FullPipe() {
        CHECK(::pipe2(ends, O_CLOEXEC) == 0);
        ::fcntl(ends[1], F_SETFL, O_NONBLOCK);
        const std::string block(4096, 'x');
        while (::write(ends[1], block.data(), block.size()) > 0) {
        }
        while (::write(ends[1], "x", 1) > 0) {
        }
        ::fcntl(ends[1], F_SETFL, 0);
    }
    void drain() const {  // lấy hết phần đang kẹt để bên ghi chạy tiếp
        ::fcntl(ends[0], F_SETFL, O_NONBLOCK);
        char block[4096];
        while (::read(ends[0], block, sizeof(block)) > 0) {
        }
    }
    ~FullPipe() {
        ::close(ends[0]);
        ::close(ends[1]);
    }
};

TEST_CASE(enabledLaserIsTurnedOffWhenTheCommandExits) {
    CliRig rig;
    CHECK_EQ(rig.run({"lrf", "enable", "--wait", "0.2"}).code, 0);
    CHECK(rig.waitFor("LRF", "00", 3));
}

// Luồng LRF lúc rảnh hay echo của chính lệnh dừng không chứng minh laser đã tắt.
TEST_CASE(lrfStopReportsSentNotConfirmed) {
    CliRig rig;
    const auto text = rig.run({"lrf", "stop", "--wait", "0.2"});
    CHECK_EQ(text.code, 0);
    CHECK_EQ(text.out, std::string("status=sent, not confirmed\n"));
    CHECK_EQ(rig.run({"--json", "lrf", "stop", "--wait", "0.2"}).out,
             std::string("{\"status\": \"sent, not confirmed\"}\n"));
}

// Gói xác nhận của lệnh ghi tới sau câu đọc lại (máy thật có lúc trả sau hơn 200 ms).
TEST_CASE(lateAcknowledgementIsNotPrintedAsTheReadBack) {
    topotek::fake::Options options;
    options.delay = std::chrono::milliseconds(300);
    CliRig rig(options);
    const auto result = rig.run({"motor", "off"});
    CHECK_EQ(result.code, 0);
    // Fake luôn trả GMS = 01 cho câu đọc; "00" chỉ có thể đến từ gói xác nhận của lệnh ghi.
    CHECK_EQ(result.out, std::string("motor=01\n"));
}

TEST_CASE(blockedStderrDoesNotHoldBackMotionOrStop) {
    CliRig rig;
    FullPipe pipe;
    CliProcess process(rig.args({"-v", "rate", "20", "0", "0.2"}), rig.fake.port(), -1, pipe.ends[1]);
    CHECK(rig.waitFor("GSM"));
    CHECK(rig.waitFor("PTZ", "00", 3));
    process.signal(SIGINT);
    CHECK(rig.waitFor("PTZ", "00", 6));  // tín hiệu đã được xử lý, lúc này mới cho log thông
    pipe.drain();
    CHECK_EQ(process.wait(std::chrono::seconds(6)).code, 128 + SIGINT);
}

// _exit bản ThreadSanitizer còn flush stderr nên tự kẹt trên khóa mà luồng ghi log đang giữ.
#ifndef __SANITIZE_THREAD__
TEST_CASE(ctrlCEndsTheProcessEvenWhileStderrStaysBlocked) {
    CliRig rig;
    FullPipe pipe;
    CliProcess process(rig.args({"-v", "rate", "20", "0", "0.2"}), rig.fake.port(), -1, pipe.ends[1]);
    CHECK(rig.waitFor("PTZ", "00", 3));
    process.signal(SIGINT);
    CHECK_EQ(process.wait(std::chrono::seconds(6)).code, 128 + SIGINT);
}
#endif

}  // namespace
