// Video với pipeline tổng hợp và pipeline hỏng; video lỗi không ảnh hưởng điều khiển.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "gui_rig.h"
#include "rtsp-setup-url.h"
#include "test_support.h"

using test::GuiRig;

namespace {

const char* const kSynthetic =
    "videotestsrc is-live=true ! video/x-raw,width=320,height=240 ! videoconvert ! "
    "video/x-raw,format=BGRx ! appsink name=sink max-buffers=1 drop=true sync=false";

bool hasFrame(GuiRig& rig) {
    return rig.window.video()->frameSize() == QSize(320, 240);
}

bool failed(GuiRig& rig) {
    return rig.window.video()->status().startsWith("video lỗi");
}

// Cổng TCP trên 127.0.0.1 nhận kết nối nhưng không bao giờ trả lời RTSP.
struct SilentServer {
    int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    int port = 0;
    SilentServer() {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t length = sizeof(address);
        if (::bind(fd, reinterpret_cast<sockaddr*>(&address), length) == 0 && ::listen(fd, 4) == 0 &&
            ::getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) == 0) {
            port = ntohs(address.sin_port);
        }
    }
    ~SilentServer() { ::close(fd); }
};

}  // namespace

TEST_CASE(mapsWidgetPointsToFramePixels) {
    const QSize widget(640, 640), frame(320, 240);  // khung 640x480, viền đen trên dưới 80 px
    CHECK(VideoWidget::mapToFrame({320, 320}, widget, frame) == QPoint(160, 120));
    CHECK(VideoWidget::mapToFrame({0, 80}, widget, frame) == QPoint(0, 0));
    CHECK(VideoWidget::mapToFrame({640, 560}, widget, frame) == QPoint(319, 239));
    CHECK(!VideoWidget::mapToFrame({320, 40}, widget, frame));
    CHECK(!VideoWidget::mapToFrame({320, 320}, widget, QSize()));
}

TEST_CASE(setupUrlKeepsTheStreamSegment) {
    const QByteArray location = "rtsp://10.0.0.1:554/stream=1";
    const auto fixed = [&](const char* request) { return correctedSetupUrl(location, request).toStdString(); };
    // Địa chỉ rtspsrc dựng ra với camera thật (Content-Base không có "/").
    CHECK_EQ(fixed("rtsp://10.0.0.1:554/realvideo"), std::string("rtsp://10.0.0.1:554/stream=1/realvideo"));
    // Đã đúng, hoặc trỏ đi nơi khác: giữ nguyên.
    CHECK_EQ(fixed("rtsp://10.0.0.1:554/stream=1/realvideo"), std::string("rtsp://10.0.0.1:554/stream=1/realvideo"));
    CHECK_EQ(fixed("rtsp://10.0.0.1:554/stream=1"), std::string("rtsp://10.0.0.1:554/stream=1"));
    CHECK_EQ(fixed("rtsp://10.0.0.2:554/realvideo"), std::string("rtsp://10.0.0.2:554/realvideo"));
}

TEST_CASE(syntheticFramesArriveAndClickMeasuresThatPixel) {
    GuiRig rig;
    rig.connectGimbal();
    VideoWidget* video = rig.window.video();
    video->startPipeline(kSynthetic);
    CHECK(test::pumpUntil([&] { return hasFrame(rig); }, 10000));
    QTest::mouseClick(video, Qt::LeftButton, Qt::NoModifier, QPoint(video->width() / 2, video->height() / 2));
    // Giữa khung 320x240 là (160,120); sai một pixel do làm tròn kích thước widget là chấp nhận được.
    CHECK(rig.sawSince(0, "TMP 1"));
    const int x = rig.window.findChild<QSpinBox*>("tpointX")->value();
    const int y = rig.window.findChild<QSpinBox*>("tpointY")->value();
    CHECK(x >= 159 && x <= 161 && y >= 119 && y <= 121);
    video->stopVideo();
    CHECK(!video->pipeline()->isRunning() && video->frameSize().isEmpty());
}

TEST_CASE(brokenPipelinesReportAndControlStillWorks) {
    GuiRig rig;
    rig.connectGimbal();
    VideoWidget* video = rig.window.video();
    video->pipeline()->setTimings(100, 10000);
    for (const char* description : {"nosuchelement ! appsink name=sink", "videotestsrc ! fakesink"}) {
        video->startPipeline(description);
        CHECK(test::pumpUntil([&] { return failed(rig); }));
    }
    video->startRtsp("rtsp://127.0.0.1:1/stream=0");
    CHECK(test::pumpUntil([&] { return failed(rig); }, 10000));
    const std::size_t before = rig.received().size();
    GuiRig::click(rig.button("Gimbal", "Home"));
    CHECK(rig.sawSince(before, "PTZ 05"));
    video->stopVideo();
    QTest::qWait(300);  // không được tự thử lại sau khi người dùng tắt
    CHECK(!video->pipeline()->isRunning());
    CHECK_EQ(video->status().toStdString(), std::string("video tắt"));
}

TEST_CASE(endOfStreamIsRetriedAutomatically) {
    GuiRig rig;
    VideoWidget* video = rig.window.video();
    video->pipeline()->setTimings(100, 10000);
    int starts = 0;
    QObject::connect(video->pipeline(), &VideoPipeline::statusChanged, video, [&](const QString& status) {
        starts += status.startsWith("đang chờ") ? 1 : 0;
    });
    video->startPipeline(QString(kSynthetic).replace("is-live=true", "num-buffers=3"));
    CHECK(test::pumpUntil([&] { return starts >= 3; }, 15000));
    video->stopVideo();
}

TEST_CASE(silentServerTriggersWatchdogAndStopsPromptly) {
    GuiRig rig;
    SilentServer server;
    CHECK(server.port > 0);
    VideoWidget* video = rig.window.video();
    video->pipeline()->setTimings(60000, 500);
    const QString url = QString("rtsp://127.0.0.1:%1/stream=0").arg(server.port);
    video->startRtsp(url);
    CHECK(test::pumpUntil([&] { return video->status().contains("không có khung hình"); }, 15000));
    video->startRtsp(url);
    QTest::qWait(200);
    QElapsedTimer timer;
    timer.start();
    rig.window.close();
    CHECK(timer.elapsed() < 5000);
}

TEST_CASE(invalidAddressDoesNotStartVideo) {
    GuiRig rig;
    rig.window.findChild<QLineEdit*>("ip")->setText("127.0.0.1 ! fakesrc");
    GuiRig::click(rig.window.findChild<QPushButton*>("video0"));
    QTest::qWait(100);
    CHECK(!rig.window.video()->pipeline()->isRunning());
}
