// Tab Gimbal: rate, goto, home, down90, stop, motor, yaw mode, calibrate, góc trực tiếp.
#include "panel-base.h"
#include "panels.h"

namespace {

using topotek::Gimbal;

constexpr int kDefaultRateSpeed = 10;  // thấp vì đơn vị (1 hay 0.1 độ/s) chưa đo

QString angles(const char* name, const std::optional<topotek::Stamped<topotek::Attitude>>& sample) {
    if (!sample) {
        return QString("%1: chưa có").arg(name);
    }
    const double age = std::chrono::duration<double>(std::chrono::steady_clock::now() - sample->at).count();
    return QString("%1: yaw %2  pitch %3  roll %4  (%5 s trước)").arg(name).arg(sample->value.yaw, 0, 'f', 2)
        .arg(sample->value.pitch, 0, 'f', 2).arg(sample->value.roll, 0, 'f', 2).arg(age, 0, 'f', 1);
}

QString attitudeText(const std::optional<topotek::Attitude>& value) {
    return value ? QString("yaw %1 pitch %2 roll %3").arg(value->yaw).arg(value->pitch).arg(value->roll)
                 : QString("không có phản hồi");
}

void addRate(PanelBase* panel) {
    auto* speedRow = panel->row("Rate");
    auto* speed = panel->spin(speedRow, "tốc độ", 1, 99, kDefaultRateSpeed);
    speed->setToolTip("Đơn vị chưa đo: Python ghi 1 °/s, PDF ghi 0.1 °/s. Chiều pitch dương cũng chưa đo "
                      "(Python: xuống, PDF: lên). Thử tốc độ thấp trước.");
    auto* buttons = panel->row();
    const auto hold = [panel, buttons, speed](const QString& text, int yaw, int pitch) {
        GimbalController* controller = panel->controller();
        panel->holdButton(buttons, text, [controller, speed, yaw, pitch] {
            const int value = speed->value();
            controller->send("rate", [=](Gimbal& g) { return g.rate(yaw * value, pitch * value); });
        }, [controller] { controller->send("stop", [](Gimbal& g) { return g.stop(); }); }, speed->toolTip());
    };
    hold("Yaw -", -1, 0);
    hold("Yaw +", 1, 0);
    hold("Pitch -", 0, -1);
    hold("Pitch +", 0, 1);
}

void addGoto(PanelBase* panel) {
    auto* targets = panel->row("Goto");
    auto* yaw = panel->real(targets, "yaw", topotek::kMinEncodableAngle, topotek::kMaxEncodableAngle, 0);
    auto* pitch = panel->real(targets, "pitch", topotek::kMinEncodableAngle, topotek::kMaxEncodableAngle, 0);
    auto* options = panel->row();
    auto* speed = panel->spin(options, "tốc độ", 1, 99, 30);
    auto* mode = panel->combo(options, "mode", {"gyro", "enc"});
    auto* wait = new QCheckBox("chờ và bù sai số");
    options->addWidget(wait);
    auto* tolerance = panel->real(options, "sai số cho phép (°)", 0.05, 10, 0.2);

    const auto go = [=](bool useYaw, bool usePitch) {
        GimbalController* controller = panel->controller();
        topotek::GotoWaitOptions settings;
        settings.move.speed = speed->value();
        settings.move.mode = mode->currentIndex() == 0 ? topotek::AngleMode::Gyro : topotek::AngleMode::Encoder;
        settings.toleranceDeg = tolerance->value();
        const std::optional<double> y = useYaw ? std::optional<double>(yaw->value()) : std::nullopt;
        const std::optional<double> p = usePitch ? std::optional<double>(pitch->value()) : std::nullopt;
        if (!wait->isChecked() || !y || !p) {
            controller->send("goto", [=](Gimbal& g) { return g.goTo(y, p, std::nullopt, settings.move); });
            return;
        }
        settings.expectedEpoch = controller->motionEpoch();  // STOP bấm sau lúc này sẽ hủy goto
        controller->runAsync("goto", [y, p, settings](Gimbal& g) {
            const auto result = g.gotoWait(*y, *p, settings);
            const QString state = result.reached ? "tới đích" : result.cancelled ? "bị hủy" : "không tới đích";
            return QString("%1, bù %2 lần, %3").arg(state).arg(result.corrections)
                .arg(attitudeText(result.attitude));
        });
    };
    auto* actions = panel->row();
    panel->button(actions, "Goto", [go] { go(true, true); });
    panel->button(actions, "Chỉ yaw", [go] { go(true, false); }, "Không chạy vòng bù sai số.");
    panel->button(actions, "Chỉ pitch", [go] { go(false, true); }, "Không chạy vòng bù sai số.");
}

void addModes(PanelBase* panel) {
    GimbalController* controller = panel->controller();
    auto* basic = panel->row("Lệnh");
    panel->command(basic, "Stop", [](Gimbal& g) { return g.stop(); });
    panel->command(basic, "Home", [](Gimbal& g) { return g.home(); });
    panel->command(basic, "Down 90", [](Gimbal& g) { return g.down90(); });
    panel->button(basic, "Calibrate", [panel, controller] {
        if (panel->confirm("Calibrate", "Calibrate làm gimbal chuyển động. Giữ máy đứng yên. Gửi lệnh?")) {
            controller->send("calibrate", [](Gimbal& g) { return g.calibrate(); });
        }
    });
    auto* motor = panel->row("Motor");
    panel->button(motor, "Motor on", [panel] {
        panel->writeThenRead("motor on", [](Gimbal& g) { return g.motor(true); }, 'G', "GMS");
    });
    panel->button(motor, "Motor off", [panel] {
        if (panel->confirm("Motor off", "Tắt motor thì gimbal mất giữ và camera có thể rơi xuống. Đỡ camera. Gửi?")) {
            panel->writeThenRead("motor off", [](Gimbal& g) { return g.motor(false); }, 'G', "GMS");
        }
    });
    auto* yaw = panel->row("Yaw mode");
    const QString tip = "Nguồn ghi ngược nhau về lock/follow (PTZ 06/07); theo bản Python, chưa đo.";
    panel->command(yaw, "Lock", [](Gimbal& g) { return g.yawMode(topotek::YawMode::Lock); }, tip);
    panel->command(yaw, "Follow", [](Gimbal& g) { return g.yawMode(topotek::YawMode::Follow); }, tip);
    panel->command(yaw, "Toggle", [](Gimbal& g) { return g.yawMode(topotek::YawMode::Toggle); }, tip);
}

void addAngles(PanelBase* panel) {
    GimbalController* controller = panel->controller();
    auto* options = panel->row("Góc");
    auto* watch = new QCheckBox("watch (luồng GIA/GAA)");
    options->addWidget(watch);
    QObject::connect(watch, &QCheckBox::clicked, controller, [controller, watch](bool on) {
        if (!controller->send("watch", [on](Gimbal& g) { return g.stream(on); })) {
            watch->setChecked(false);
        }
    });
    QObject::connect(controller, &GimbalController::connectedChanged, watch, [watch] { watch->setChecked(false); });
    panel->button(options, "Đọc góc", [controller] {
        controller->runAsync("attitude", [](Gimbal& g) {
            const auto gyro = g.attitude(topotek::AngleMode::Gyro);
            const auto encoder = g.attitude(topotek::AngleMode::Encoder);
            return "gyro " + attitudeText(gyro) + "; encoder " + attitudeText(encoder);
        });
    });
    auto* live = panel->text();
    QObject::connect(controller, &GimbalController::tick, live, [controller, live] {
        const auto telemetry = controller->telemetry();
        live->setText(angles("gyro", telemetry.gyro) + "\n" + angles("encoder", telemetry.encoder));
    });
}

}  // namespace

QWidget* makeGimbalPanel(GimbalController* controller) {
    auto* panel = new PanelBase(controller);
    addRate(panel);
    addGoto(panel);
    addModes(panel);
    addAngles(panel);
    panel->finish();
    return panel;
}
