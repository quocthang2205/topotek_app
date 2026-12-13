// Tab Lens: zoom, focus, zfp, aperture, mag, dzoom.
#include <memory>

#include "panel-base.h"
#include "panels.h"

namespace {

using topotek::Gimbal;

const char* const kNoEffect = "Tác giả bản Python không thấy tác dụng trên KHT30B; máy của bạn chưa đo.";
const char* const kUntried = "Chưa được thử trên máy thật.";

// Giữ để chạy: start và stop là hai lệnh ghi của cùng một chuyển động.
void hold(PanelBase* panel, QHBoxLayout* row, const QString& text, const GimbalController::Action& start,
          const GimbalController::Action& stop, const QString& tip = {}) {
    GimbalController* controller = panel->controller();
    panel->holdButton(row, text, [controller, text, start] { controller->send(text, start); },
                      [controller, text, stop] { controller->send(text + " dừng", stop); }, tip);
}

void readPosition(PanelBase* panel, QHBoxLayout* row, const QString& name,
                  std::optional<int> (Gimbal::*read)()) {
    GimbalController* controller = panel->controller();
    panel->button(row, "Đọc " + name, [controller, name, read] {
        controller->runAsync(name, [read](Gimbal& g) {
            const auto position = (g.*read)();
            return position ? QString::number(*position) : QString("không có phản hồi");
        });
    });
}

void addZoomFocus(PanelBase* panel) {
    using topotek::FocusAction;
    using topotek::ZoomDir;
    const auto zoomStop = [](Gimbal& g) { return g.zoom(ZoomDir::Stop); };
    const auto focusStop = [](Gimbal& g) { return g.focus(FocusAction::Stop); };
    auto* zoom = panel->row("Zoom");
    const QString zoomTip = "Nguồn ghi ngược nhau về vào/ra (ZMC 01/02); theo bản Python, chưa đo.";
    hold(panel, zoom, "Zoom in", [](Gimbal& g) { return g.zoom(ZoomDir::In); }, zoomStop, zoomTip);
    hold(panel, zoom, "Zoom out", [](Gimbal& g) { return g.zoom(ZoomDir::Out); }, zoomStop, zoomTip);
    readPosition(panel, zoom, "zoompos", &Gimbal::zoomPosition);
    auto* focus = panel->row("Focus");
    hold(panel, focus, "Focus near", [](Gimbal& g) { return g.focus(FocusAction::Near); }, focusStop, kNoEffect);
    hold(panel, focus, "Focus far", [](Gimbal& g) { return g.focus(FocusAction::Far); }, focusStop, kNoEffect);
    panel->command(focus, "Auto", [](Gimbal& g) { return g.focus(FocusAction::Auto); }, kNoEffect);
    panel->command(focus, "Manual", [](Gimbal& g) { return g.focus(FocusAction::Manual); }, kNoEffect);
    readPosition(panel, focus, "focuspos", &Gimbal::focusPosition);

    auto* direct = panel->row("ZFP");
    auto* useZoom = new QCheckBox("đặt zoom");
    auto* useFocus = new QCheckBox("đặt focus");
    direct->addWidget(useZoom);
    auto* zoomValue = panel->spin(direct, {}, -32768, 32767, 0);
    direct->addWidget(useFocus);
    auto* focusValue = panel->spin(direct, {}, -32768, 32767, 0);
    panel->button(direct, "Gửi zfp", [=] {
        const std::optional<int> z = useZoom->isChecked() ? std::optional<int>(zoomValue->value()) : std::nullopt;
        const std::optional<int> f = useFocus->isChecked() ? std::optional<int>(focusValue->value()) : std::nullopt;
        panel->writeThenRead("zfp", [z, f](Gimbal& g) { return g.setZoomFocus(z, f); }, 'M', "ZOM");
    }, kUntried);
}

void addApertureMag(PanelBase* panel) {
    using topotek::ApertureAction;
    const auto stop = [](Gimbal& g) { return g.aperture(ApertureAction::Stop); };
    auto* aperture = panel->row("Aperture");
    hold(panel, aperture, "Aperture -", [](Gimbal& g) { return g.aperture(ApertureAction::Less); }, stop, kUntried);
    hold(panel, aperture, "Aperture +", [](Gimbal& g) { return g.aperture(ApertureAction::More); }, stop, kUntried);

    auto* mag = panel->row("Mag");
    auto* times = panel->real(mag, "x", 0, 999.9, 1, 1);
    panel->button(mag, "Đặt mag", [panel, times] {
        const double value = times->value();
        panel->writeThenRead("mag", [value](Gimbal& g) { return g.setMagnification(value); }, 'M', "MUL");
    }, kNoEffect);
    GimbalController* controller = panel->controller();
    panel->button(mag, "Đọc mag", [controller] {
        controller->runAsync("mag đọc", [](Gimbal& g) {
            const auto value = g.magnification();
            return value ? QString::number(*value) + "x" : QString("không có phản hồi");
        });
    }, "Giá trị đọc không theo zoom thật trên KHT30B của tác giả bản Python.");
}

void addDigitalZoom(PanelBase* panel) {
    using topotek::DzoomStep;
    auto* row = panel->row("DZoom");
    auto* camera = panel->spin(row, "cam", 0, 9, 0);
    auto* times = panel->real(row, "x", 0, 99.9, 1, 1);
    panel->button(row, "Đặt dzoom", [panel, camera, times] {
        const int cam = camera->value();
        const double value = times->value();
        panel->writeThenRead("dzoom", [=](Gimbal& g) { return g.digitalZoom(cam, value); }, 'D', "DZM");
    }, kNoEffect);
    auto* steps = panel->row();
    const auto step = [panel, steps, camera](const QString& text, DzoomStep value) {
        panel->button(steps, text, [panel, camera, text, value] {
            const int cam = camera->value();
            panel->writeThenRead(text, [=](Gimbal& g) { return g.digitalZoomStep(cam, value); }, 'D', "DZM");
        }, kNoEffect);
    };
    step("DZoom lên", DzoomStep::Up);
    step("DZoom xuống", DzoomStep::Down);
    step("DZoom dừng", DzoomStep::Stop);
    GimbalController* controller = panel->controller();
    const auto holdStep = [panel, steps, camera, controller](const QString& text, DzoomStep value) {
        // Lệnh dừng phải trúng camera lúc bắt đầu giữ, dù ô cam đã đổi.
        auto held = std::make_shared<int>(0);
        panel->holdButton(steps, text, [controller, camera, held, text, value] {
            *held = camera->value();
            const int cam = *held;
            controller->send(text, [=](Gimbal& g) { return g.digitalZoomStep(cam, value); });
        }, [controller, held, text] {
            const int cam = *held;
            controller->send(text + " dừng", [=](Gimbal& g) { return g.digitalZoomStep(cam, DzoomStep::Stop); });
        }, kNoEffect);
    };
    holdStep("Giữ DZoom lên", DzoomStep::HoldUp);
    holdStep("Giữ DZoom xuống", DzoomStep::HoldDown);
    panel->button(steps, "Đọc dzoom", [controller] {
        controller->runAsync("dzoom đọc", [](Gimbal& g) {
            const auto info = g.readDigitalZoom();
            if (!info) {
                return QString("không có phản hồi");
            }
            return info->thermalX && info->visibleX
                       ? QString("nhiệt %1x, ảnh thường %2x").arg(*info->thermalX).arg(*info->visibleX)
                       : QString::fromStdString(info->raw);
        });
    });
}

}  // namespace

QWidget* makeLensPanel(GimbalController* controller) {
    auto* panel = new PanelBase(controller);
    addZoomFocus(panel);
    addApertureMag(panel);
    addDigitalZoom(panel);
    panel->finish();
    return panel;
}
