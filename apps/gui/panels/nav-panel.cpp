// Tab Nav: nạp GPS/UAV cho gimbal và đồng bộ giờ.
#include "panel-base.h"
#include "panels.h"

namespace {

using topotek::Gimbal;

const char* const kNoEffect = "Tác giả bản Python không thấy tác dụng trên KHT30B; máy của bạn chưa đo.";

void addGps(PanelBase* panel) {
    auto* position = panel->row("GPS");
    auto* lon = panel->real(position, "lon", -180, 180, 0, 7);
    auto* lat = panel->real(position, "lat", -90, 90, 0, 7);
    auto* rest = panel->row();
    auto* alt = panel->real(rest, "alt (m)", -10000, 100000, 0, 1);
    auto* heading = panel->real(rest, "heading", -327.68, 327.67, 0);
    GimbalController* controller = panel->controller();
    auto* actions = panel->row();
    panel->button(actions, "Gửi gps (nhị phân)", [=] {
        const topotek::GpsFix fix{heading->value(), lon->value(), lat->value(), alt->value()};
        controller->send("gps", [fix](Gimbal& g) { return g.feedGps(fix); });
    }, kNoEffect);
    panel->button(actions, "Gửi gpstext", [=] {
        const double x = lon->value(), y = lat->value(), z = alt->value(), h = heading->value();
        controller->send("gpstext", [=](Gimbal& g) { return g.feedGpsText(x, y, z, h); });
    }, "Chưa được thử trên máy thật.");
}

void addUav(PanelBase* panel) {
    auto* attitude = panel->row("UAV");
    auto* yaw = panel->real(attitude, "yaw", -327.68, 327.67, 0);
    auto* pitch = panel->real(attitude, "pitch", -327.68, 327.67, 0);
    auto* roll = panel->real(attitude, "roll", -327.68, 327.67, 0);
    auto* motion = panel->row();
    auto* speed = panel->real(motion, "speed (m/s)", 0, 655.35, 0);
    auto* track = panel->real(motion, "track", 0, 655.35, 0);
    GimbalController* controller = panel->controller();
    panel->button(motion, "Gửi uav", [=] {
        const topotek::UavState state{yaw->value(), pitch->value(), roll->value(), speed->value(), track->value()};
        controller->send("uav", [state](Gimbal& g) { return g.feedUav(state); });
    }, kNoEffect);
}

}  // namespace

QWidget* makeNavPanel(GimbalController* controller) {
    auto* panel = new PanelBase(controller);
    addGps(panel);
    addUav(panel);
    auto* time = panel->row("Đồng bộ giờ");
    const QString tip = "Chưa được thử trên máy thật.";
    panel->command(time, "synctime UTC", [](Gimbal& g) { return g.syncTimeUtc(); }, tip);
    panel->command(time, "synctime giờ máy (TIM)", [](Gimbal& g) { return g.syncTimeLocal(); }, tip);
    panel->finish();
    return panel;
}
