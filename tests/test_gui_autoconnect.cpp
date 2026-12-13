// Tự kết nối: mặc định tắt, chỉ gửi gói đọc, tôn trọng nút Ngắt.
#include <QToolButton>

#include "gui_rig.h"
#include "test_support.h"

namespace {

using test::GuiRig;

QToolButton* autoButton(MainWindow& window) {
    return window.findChild<QToolButton*>("autoConnect");
}

bool onlyReads(const std::vector<std::string>& packets) {
    for (const std::string& packet : packets) {
        if (packet.rfind("PA2 ", 0) != 0) {
            return false;
        }
    }
    return true;
}

}  // namespace

TEST_CASE(offByDefaultSoNothingIsSentOnStartup) {
    GuiRig rig;
    CHECK(!autoButton(rig.window)->isChecked());
    QTest::qWait(2500);
    CHECK(!rig.window.controller()->isConnected());
    CHECK(rig.window.video()->isStopped());
    CHECK(rig.received().empty());
}

TEST_CASE(connectsStartsVideoAndKeepsAskingWithReadsOnly) {
    GuiRig rig;
    autoButton(rig.window)->click();
    CHECK(rig.window.controller()->isConnected());
    CHECK(!rig.window.video()->isStopped());
    CHECK(test::pumpUntil([&] { return rig.received().size() >= 2; }, 6000));
    CHECK(onlyReads(rig.received()));
}

TEST_CASE(disconnectStaysDisconnectedAndSwitchingOffStopsAsking) {
    GuiRig rig;
    autoButton(rig.window)->click();
    CHECK(rig.window.controller()->isConnected());
    rig.window.findChild<QPushButton*>("disconnect")->click();
    QTest::qWait(12000);  // quá chu kỳ thử lại
    CHECK(!rig.window.controller()->isConnected());

    rig.connectGimbal();
    autoButton(rig.window)->click();  // tắt
    const std::size_t before = rig.settledCount();
    QTest::qWait(4500);
    CHECK_EQ(rig.received().size(), before);
}

TEST_CASE(turningItBackOnRespectsAVideoAlreadyPlaying) {
    GuiRig rig;
    rig.window.video()->startPipeline("videotestsrc ! video/x-raw,format=BGRx ! appsink name=sink");
    CHECK(test::pumpUntil([&] { return !rig.window.video()->frameSize().isEmpty(); }, 6000));
    const QSize size = rig.window.video()->frameSize();
    autoButton(rig.window)->click();
    CHECK(rig.window.video()->frameSize() == size);  // không bị thay bằng luồng RTSP
}
