#include "touch-move.h"

#include <cmath>
#include <memory>

#include "overlay.h"

namespace {

using topotek::Gimbal;

// Ước lượng từ ống kính 5.15 mm trên cảm biến 1/2.8" theo trang bán lại, chưa đo trên máy.
constexpr double kDefaultFovDeg = 57.0;
constexpr int kSpeed = 30;
constexpr double kDeadZone = 0.01;  // phần bề rộng hình: chạm gần giữa thì không xoay
constexpr double kPi = 3.14159265358979323846;
const char* const kReadJob = "đọc góc để xoay";

struct Pending {
    std::optional<topotek::Attitude> from;
    double yawStep = 0;
    double pitchStep = 0;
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
        // Tiêu cự tính theo đơn vị "bề rộng hình", cùng đơn vị với offset.
        const double focal = 0.5 * zoom->value() / std::tan(fov->value() * kPi / 360.0);
        const auto degrees = [focal](double distance) { return std::atan(distance / focal) * 180.0 / kPi; };
        auto next = Pending{};
        // Mặc định giống joystick: sang phải là yaw dương, lên trên là pitch âm.
        next.yawStep = invertYaw->isChecked() ? -degrees(offset.x()) : degrees(offset.x());
        next.pitchStep = invertPitch->isChecked() ? -degrees(offset.y()) : degrees(offset.y());
        next.epoch = controller->motionEpoch();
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
                             if (job != kReadJob || !*from || controller->motionEpoch() != pending->epoch) {
                                 return;
                             }
                             const double yaw = (*from)->yaw + pending->yawStep;
                             const double pitch = (*from)->pitch + pending->pitchStep;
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
