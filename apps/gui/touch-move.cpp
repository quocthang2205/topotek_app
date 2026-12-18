#include "touch-move.h"

#include <cmath>
#include <memory>

#include "camera-view.h"
#include "overlay.h"

namespace {

using topotek::Gimbal;

constexpr int kSpeed = 30;
constexpr double kDeadZone = 0.01;  // phần bề rộng hình: chạm gần giữa thì không xoay
const char* const kReadJob = "đọc góc để xoay";

struct Pending {
    std::optional<topotek::Attitude> from;
    QPointF offset;
    double fov = kDefaultFovDeg;
    double zoom = 1;
    bool invertYaw = false;
    bool invertPitch = false;
    std::uint64_t epoch = 0;
};

}  // namespace

PanelBase* makeTouchMove(GimbalController* controller, VideoWidget* video, QAbstractButton* toggle,
                         const QCheckBox* invertYaw, const QCheckBox* invertPitch) {
    PanelBase* overlay = makeOverlay(controller, "touchOverlay", "Chạm để xoay");
    auto* view = overlay->row();
    auto* fov = overlay->real(view, "góc nhìn ngang ở 1x (°)", 10, 120, kDefaultFovDeg, 1);
    fov->setObjectName("touchFov");
    auto* scale = overlay->row();
    auto* zoom = overlay->real(scale, "zoom đang hiện trên hình", 1, 30, 1, 1);
    zoom->setObjectName("touchZoom");
    overlay->text("Đi quá: giảm góc nhìn. Chưa tới: tăng.\nSai chiều: dùng ô đảo ở Joystick.")->setWordWrap(false);

    QObject::connect(toggle, &QAbstractButton::toggled, overlay, [overlay, video](bool on) {
        overlay->setVisible(on);
        video->setClickToMove(on);
    });

    auto pending = std::make_shared<Pending>();
    QObject::connect(video, &VideoWidget::pictureClicked, overlay, [=](const QPointF& offset) {
        if (std::hypot(offset.x(), offset.y()) < kDeadZone) {
            return;
        }
        auto next = Pending{};
        next.offset = offset;
        next.fov = fov->value();
        next.zoom = zoom->value();
        next.invertYaw = invertYaw->isChecked();
        next.invertPitch = invertPitch->isChecked();
        next.epoch = controller->steerEpoch();
        auto from = std::make_shared<std::optional<topotek::Attitude>>();
        const bool started = controller->runAsync(kReadJob, [from](Gimbal& g) {
            *from = g.attitude(topotek::AngleMode::Gyro);
            return *from ? QString("xong") : QString("không có phản hồi, không xoay");
        });
        if (!started) {
            return;  // lần chạm trước còn đang đọc góc
        }
        *pending = next;
        QObject::connect(controller, &GimbalController::jobFinished, overlay,
                         [controller, pending, from](const QString& job, const QString&) {
                             // STOP hay lệnh chuyển động khác sau lúc chạm thì bỏ lần chạm này.
                             if (job != kReadJob || !*from || controller->steerEpoch() != pending->epoch) {
                                 return;
                             }
                             // Mặc định giống joystick: sang phải là yaw dương, lên trên là pitch âm.
                             const Turn turn = turnTo(pending->offset.x(), pending->offset.y(), pending->fov,
                                                      pending->zoom, (*from)->pitch);
                             const double yaw =
                                 std::remainder((*from)->yaw + (pending->invertYaw ? -turn.yaw : turn.yaw), 360.0);
                             const double pitch = (*from)->pitch + (pending->invertPitch ? -turn.pitch : turn.pitch);
                             from->reset();  // kết nối cũ không được gửi lại ở lần chạm sau
                             controller->send("chạm để xoay", [yaw, pitch](Gimbal& g) {
                                 topotek::MoveOptions move;
                                 move.speed = kSpeed;
                                 return g.goTo(yaw, pitch, std::nullopt, move);
                             });
                         });
    });
    return overlay;
}
