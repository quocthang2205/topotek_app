// Tab Image: pip, palette, day/night, fog, rotate, res, codec, bitrate.
#include "panel-base.h"
#include "model-features.h"
#include "panels.h"

namespace {

using topotek::Gimbal;

void addDisplay(PanelBase* panel) {
    auto* pip = panel->row("PiP");
    auto* pipMode = panel->combo(pip, "kiểu", {"0", "1", "2", "3"});
    pipMode->setObjectName("pipMode");
    panel->button(pip, "Đặt pip", [panel, pipMode] {
        const int mode = pipMode->currentIndex();
        panel->writeThenRead("pip", [mode](Gimbal& g) { return g.pip(mode); }, 'D', "PIP");
    });
    panel->button(pip, "PiP kế tiếp", [panel] {
        panel->writeThenRead("pip kế", [](Gimbal& g) { return g.pip(); }, 'D', "PIP");
    });
    markFullModelOnly(pip);  // một camera thì không có hình trong hình
    auto* palette = panel->row("Palette");
    QStringList indexes;
    for (int i = 0; i <= 0x0B; ++i) {
        indexes << QString::number(i);
    }
    auto* index = panel->combo(palette, "số", indexes);
    index->setObjectName("paletteIndex");
    panel->button(palette, "Đặt palette", [panel, index] {
        const int value = index->currentIndex();
        panel->writeThenRead("palette", [value](Gimbal& g) { return g.palette(value); }, 'D', "IMG");
    });
    panel->button(palette, "Palette kế tiếp", [panel] {
        panel->writeThenRead("palette kế", [](Gimbal& g) { return g.palette(); }, 'D', "IMG");
    });
    markFullModelOnly(palette);
    auto* light = panel->row("Ngày/đêm");
    panel->command(light, "Day", [](Gimbal& g) { return g.day(); });
    panel->command(light, "Night", [](Gimbal& g) { return g.night(); });

    auto* fog = panel->row("Fog");
    auto* fogMode = panel->combo(fog, "mode", {"off", "auto", "manual"});
    auto* intensity = panel->spin(fog, "mức", 0, 255, 0);
    panel->button(fog, "Đặt fog", [panel, fogMode, intensity] {
        const auto mode = static_cast<topotek::FogMode>(fogMode->currentIndex());
        const int value = intensity->value();
        panel->writeThenRead("fog", [=](Gimbal& g) { return g.fog(mode, value); }, 'D', "DFG");
    }, "Chưa được thử trên máy thật.");
    auto* rotate = panel->row("Xoay ảnh");
    const QString noEffect = "Đổi cài đặt trên gimbal; tác giả bản Python thấy hình không xoay. Muốn xoay hình "
                             "đang xem thì dùng nút 'Xoay hình 180°' dưới video.";
    for (const int degrees : {0, 180}) {
        panel->button(rotate, QString("Rotate %1").arg(degrees), [panel, degrees] {
            panel->writeThenRead("rotate", [degrees](Gimbal& g) { return g.rotate(degrees); }, 'D', "ROT");
        }, noEffect);
    }
}

void addEncoder(PanelBase* panel) {
    auto* resolution = panel->row("Độ phân giải");
    auto* target = panel->combo(resolution, "đích", {"0 record", "1 photo", "2 rtsp"});
    auto* level = panel->spin(resolution, "mức", 0, 3, 0);
    panel->button(resolution, "Đặt res", [panel, target, level] {
        const int to = target->currentIndex();
        const int value = level->value();
        panel->writeThenRead("res", [=](Gimbal& g) { return g.resolution(to, value); }, 'D', "VID");
    }, "Cấu hình được ghi lên gimbal.");
    auto* codec = panel->row("Codec");
    auto* stream = panel->spin(codec, "stream", 0, 9, 0);
    auto* format = panel->combo(codec, "codec", {"h264", "h265"});
    panel->button(codec, "Đặt codec", [panel, stream, format] {
        const int number = stream->value();
        const bool h265 = format->currentIndex() == 1;
        panel->controller()->send("codec", [=](Gimbal& g) { return g.codec(number, h265); });
    }, "Cấu hình được ghi lên gimbal.");

    const QString tip = "Chưa được thử (tác giả bản Python đọc lại ra K0). Ghi lên gimbal.";
    auto* kbps = panel->row("Bitrate");
    auto* kilobits = panel->spin(kbps, "kbps", 50, 99999, 4000);
    panel->button(kbps, "Đặt kbps", [panel, kilobits] {
        const int value = kilobits->value();
        panel->writeThenRead("bitrate", [value](Gimbal& g) { return g.bitrateKbps(value); }, 'D', "BIT");
    }, tip);
    auto* mbps = panel->row();
    auto* megabits = panel->spin(mbps, "Mbps", 1, 8, 4);
    panel->button(mbps, "Đặt Mbps", [panel, megabits] {
        const int value = megabits->value();
        panel->writeThenRead("bitrate", [value](Gimbal& g) { return g.bitrateMbps(value); }, 'D', "BIT");
    }, tip);
    GimbalController* controller = panel->controller();
    panel->button(mbps, "Đọc bitrate", [controller] {
        controller->runAsync("bitrate đọc", [](Gimbal& g) {
            const auto value = g.readBitrate();
            return value ? QString::fromStdString(*value) : QString("không có phản hồi");
        });
    });
}

}  // namespace

QWidget* makeImagePanel(GimbalController* controller) {
    auto* panel = new PanelBase(controller);
    addDisplay(panel);
    addEncoder(panel);
    panel->finish();
    return panel;
}
