// Địa chỉ SETUP mà rtspsrc thật sự gửi đi khi camera trả Content-Base không có "/".
#include "fake_rtsp_camera.h"
#include "gui_rig.h"
#include "test_support.h"
#include "video-widget.h"

TEST_CASE(setupRequestKeepsTheStreamSegment) {
    test::app();
    test::FakeRtspCamera camera;
    CHECK(camera.port() > 0);
    const std::string base = "rtsp://127.0.0.1:" + std::to_string(camera.port()) + "/stream=1";
    VideoWidget video;
    video.pipeline()->setTimings(60000, 60000);  // không tự thử lại giữa chừng
    video.startRtsp(QString::fromStdString(base));
    CHECK(test::pumpUntil([&] { return !camera.setupUrl().empty(); }, 15000));
    CHECK_EQ(camera.setupUrl(), base + "/realvideo");
    video.stopVideo();
}
