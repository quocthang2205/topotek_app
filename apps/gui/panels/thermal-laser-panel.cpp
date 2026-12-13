// Tab Thermal/Laser: temps, trange, tpoint (kể cả bấm lên video), lrf.
#include "panel-base.h"
#include "panels.h"
#include "video-widget.h"

namespace {

using topotek::Gimbal;
using topotek::LrfMode;
using topotek::Millis;

void addThermal(PanelBase* panel, VideoWidget* video) {
    GimbalController* controller = panel->controller();
    auto* temps = panel->row("Nhiệt độ");
    panel->button(temps, "Đọc temps", [controller] {
        controller->runAsync("temps", [](Gimbal& g) {
            const auto value = g.temperatures();
            if (!value) {
                return QString("không có gói nhiệt độ");
            }
            return QString("max %1 °C tại (%2,%3), min %4 °C tại (%5,%6), tâm %7 °C").arg(value->maxC)
                .arg(value->maxX).arg(value->maxY).arg(value->minC).arg(value->minX).arg(value->minY)
                .arg(value->centerC);
        });
    });
    panel->command(temps, "Dải 1 (-20..150)", [](Gimbal& g) { return g.temperatureRange(false); },
                   "Chưa được thử trên máy thật.");
    panel->command(temps, "Dải 2 (-20..550)", [](Gimbal& g) { return g.temperatureRange(true); },
                   "Chưa được thử trên máy thật.");

    auto* point = panel->row("tpoint");
    auto* x = panel->spin(point, "x", 0, 9999, 0);
    auto* y = panel->spin(point, "y", 0, 9999, 0);
    auto* w = panel->spin(point, "w", 0, 99, 0);
    auto* h = panel->spin(point, "h", 0, 99, 0);
    x->setObjectName("tpointX");
    y->setObjectName("tpointY");
    const auto measure = [controller, x, y, w, h] {
        const int px = x->value(), py = y->value(), pw = w->value(), ph = h->value();
        controller->runAsync("tpoint", [=](Gimbal& g) {
            const auto raw = g.temperatureRegion(px, py, pw, ph);
            return raw ? "raw " + QString::fromStdString(*raw) : QString("không có phản hồi");
        });
    };
    panel->button(point, "Đo tpoint", measure,
                  "Chưa được thử trên máy thật. Gói chỉ chứa x, y tới 999. Hệ tọa độ của gimbal chưa đo.");
    QObject::connect(video, &VideoWidget::framePointClicked, x, [x, y, measure](const QPoint& clicked) {
        x->setValue(clicked.x());
        y->setValue(clicked.y());
        measure();
    });
}

void addLaser(PanelBase* panel) {
    GimbalController* controller = panel->controller();
    auto* laser = panel->row("Laser");
    panel->button(laser, "LRF single", [controller] {
        controller->runAsync("lrf", [](Gimbal& g) {
            const auto result = g.lrf(LrfMode::Single);
            if (!result.distanceM) {
                return QString::fromStdString(result.status);
            }
            QString text = QString("%1 m").arg(*result.distanceM);
            if (result.lon && result.lat) {
                text += " " + QString::fromStdString(*result.lon + " " + *result.lat);
            }
            return text;
        });
    }, "Phát laser.");
    // Bật/tắt laser gửi ngay trên UI thread (không chờ) để lệnh tắt không bao giờ đi trước lệnh bật.
    const auto lrf = [controller](const QString& name, LrfMode mode) {
        controller->send(name, [mode](Gimbal& g) { return g.lrf(mode, Millis(0)).sent; });
    };
    panel->button(laser, "LRF liên tục", [panel, lrf] {
        if (panel->confirm("Laser liên tục", "Laser phát liên tục tới khi bấm LRF stop. Không chĩa vào người. Bật?")) {
            lrf("lrf cont", LrfMode::Continuous);
        }
    });
    panel->button(laser, "LRF stop", [lrf] { lrf("lrf stop", LrfMode::Stop); });
    panel->button(laser, "LRF enable", [lrf] { lrf("lrf enable", LrfMode::Enable); },
                  "Coi như laser đang phát. Tắt bằng LRF stop, STOP, ngắt kết nối hoặc đóng app.");

    auto* distance = panel->text("Khoảng cách: chưa có");
    QObject::connect(controller, &GimbalController::tick, distance, [controller, distance] {
        const auto sample = controller->telemetry().distanceM;
        if (!sample) {
            distance->setText("Khoảng cách: chưa có");
            return;
        }
        // Luôn kèm tuổi: số cũ không được đọc như kết quả của lần đo vừa hỏng.
        const double age = std::chrono::duration<double>(std::chrono::steady_clock::now() - sample->at).count();
        distance->setText(QString("Số đo gần nhất: %1 m (%2 s trước)").arg(sample->value).arg(age, 0, 'f', 1));
    });
}

}  // namespace

QWidget* makeThermalLaserPanel(GimbalController* controller, VideoWidget* video) {
    auto* panel = new PanelBase(controller);
    addThermal(panel, video);
    addLaser(panel);
    panel->finish();
    return panel;
}
