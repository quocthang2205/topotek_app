#include "track-target.h"

#include "camera-view.h"
#include "overlay.h"
#include "track-session.h"

PanelBase* makeTrackTarget(GimbalController* controller, VideoWidget* video, QAbstractButton* toggle,
                           const QCheckBox* invertYaw, const QCheckBox* invertPitch) {
    PanelBase* overlay = makeOverlay(controller, "trackOverlay", "Bám mục tiêu");
    TrackSession::Inputs in{};
    in.invertYaw = invertYaw;
    in.invertPitch = invertPitch;
    in.state = overlay->text("trạng thái: chạm vào vật cần bám");
    in.state->setObjectName("trackState");
    auto* first = overlay->row();
    in.size = overlay->real(first, "cỡ ô (% bề rộng hình)", 3, 40, 10, 0);
    in.size->setObjectName("trackSize");
    in.maxSpeed = overlay->spin(first, "tốc độ tối đa (°/s)", 1, 60, 20);
    in.maxSpeed->setObjectName("trackSpeed");
    auto* second = overlay->row();
    in.fov = overlay->real(second, "góc nhìn ngang ở 1x (°)", 10, 120, kDefaultFovDeg, 1);
    in.fov->setObjectName("trackFov");
    in.zoom = overlay->real(second, "zoom đang hiện", 1, 30, 1, 1);
    in.zoom->setObjectName("trackZoom");
    in.zoom->setToolTip("Nhập đúng số đang hiện trên hình: nhập nhỏ hơn thật thì gimbal sẽ lắc.");
    auto* third = overlay->row();
    in.delay = overlay->spin(third, "độ trễ hình (ms)", 0, 1500, 300);
    in.delay->setObjectName("trackDelay");
    in.delay->setToolTip("Từ lúc camera chụp tới lúc app nhận hình. 300 ms là ước lượng, chưa đo.");
    in.lead = overlay->real(third, "nhìn đón (s)", 0, 2, 0, 1);
    in.lead->setObjectName("trackLead");
    in.lead->setToolTip("Lớn hơn 0 thì chừa khung hình phía trước hướng vật đang chạy.");
    auto* feed = new QCheckBox("bù vận tốc vật");
    feed->setObjectName("trackFeedForward");
    feed->setChecked(true);
    feed->setToolTip("Bám vật chạy nhanh sát hơn. Gimbal lắc qua lại thì kiểm ô zoom, hoặc tắt ô này.");
    third->addWidget(feed);
    in.feedForward = feed;
    auto* actions = overlay->row();

    auto* session = new TrackSession(controller, video, in, overlay);
    overlay->button(actions, "Dừng bám", [session] { session->finish("đã dừng", true); })->setObjectName("trackStop");
    QObject::connect(video, &VideoWidget::trackPointClicked, session,
                     [session](const QPointF& point) { session->begin(point); });
    QObject::connect(toggle, &QAbstractButton::toggled, session, [=](bool on) {
        overlay->setVisible(on);
        video->setClickToTrack(on);
        if (!on) {
            session->finish("đã tắt", true);
        }
    });
    if (!TargetTracker::available()) {
        toggle->setEnabled(false);
        toggle->setToolTip("App này được dựng không có OpenCV nên không bám được.");
    }
    return overlay;
}
