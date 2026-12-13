// Thanh phải và các bảng phủ trên video: gimbal, khung hình, zoom, bảng màu, joystick.
#include <QButtonGroup>
#include <QComboBox>
#include <memory>

#include "bar-widgets.h"
#include "camera-overlays.h"
#include "joystick.h"
#include "model-features.h"
#include "overlay.h"
#include "panels/panel-base.h"
#include "side-bars.h"

namespace {

using topotek::Gimbal;

void quick(QHBoxLayout* row, const QString& text, QPushButton* target) {
    auto* button = new QPushButton(text);
    button->setAutoDefault(false);
    forwardTo(button, target);
    row->addWidget(button);
}

// Đẩy theo hướng bằng PTZ 01..04: tốc độ do gimbal quyết định, nhả nút là dừng.
void addJogButtons(PanelBase* overlay, GimbalController* controller) {
    overlay->text("Đẩy theo hướng, giữ để chạy");
    const auto stop = [controller] {
        controller->send("dừng", [](topotek::Gimbal& g) { return g.stop(); });
    };
    auto* row = overlay->row();
    for (const auto& [text, direction] : {std::pair{"Lên", topotek::JogDir::Up},
                                          std::pair{"Xuống", topotek::JogDir::Down},
                                          std::pair{"Trái", topotek::JogDir::Left},
                                          std::pair{"Phải", topotek::JogDir::Right}}) {
        const QString name = text;
        const topotek::JogDir way = direction;
        overlay->holdButton(row, name, [controller, name, way] {
            controller->send("đẩy " + name, [way](topotek::Gimbal& g) { return g.jog(way); });
        }, stop, "Giữ để chạy, nhả là dừng.");
    }
}

PanelBase* gimbalOverlay(GimbalController* controller, QTabWidget* tabs) {
    PanelBase* overlay = makeOverlay(controller, "gimbalOverlay", "Gimbal");
    auto* modes = overlay->row();
    for (const char* name : {"Follow", "Lock", "Home", "Down 90"}) {
        quick(modes, name, tabButton(tabs, "Gimbal", name));
    }
    auto* motor = overlay->row();
    quick(motor, "Motor on", tabButton(tabs, "Gimbal", "Motor on"));
    quick(motor, "Motor off", tabButton(tabs, "Gimbal", "Motor off"));
    addJogButtons(overlay, controller);
    return overlay;
}

// Chọn giá trị trong ô của tab rồi bấm nút "Đặt" ở đó.
QPushButton* choice(QHBoxLayout* row, QTabWidget* tabs, const QString& combo, const QString& apply, int index,
            const QString& text) {
    auto* button = new QPushButton(text);
    button->setAutoDefault(false);
    auto* box = tabs->findChild<QComboBox*>(combo);
    QPushButton* target = tabButton(tabs, "Image", apply);
    button->setEnabled(box && target);
    if (box && target) {
        QObject::connect(button, &QPushButton::clicked, target, [box, target, index] {
            box->setCurrentIndex(index);
            target->click();
        });
    }
    row->addWidget(button);
    return button;
}

PanelBase* viewOverlay(GimbalController* controller, QTabWidget* tabs) {
    PanelBase* overlay = makeOverlay(controller, "viewOverlay", "Khung hình");
    auto* row = overlay->row();
    for (int mode = 0; mode < 4; ++mode) {
        markFullModelOnly(choice(row, tabs, "pipMode", "Đặt pip", mode, QString("PiP %1").arg(mode)));
    }
    auto* light = overlay->row();
    quick(light, "Day", tabButton(tabs, "Image", "Day"));
    quick(light, "Night", tabButton(tabs, "Image", "Night"));
    return overlay;
}

PanelBase* paletteOverlay(GimbalController* controller, QTabWidget* tabs) {
    PanelBase* overlay = makeOverlay(controller, "paletteOverlay", "Bảng màu nhiệt");
    QHBoxLayout* row = nullptr;
    for (int index = 0; index <= 0x0B; ++index) {
        if (index % 6 == 0) {
            row = overlay->row();
        }
        choice(row, tabs, "paletteIndex", "Đặt palette", index, QString::number(index));
    }
    return overlay;
}

PanelBase* zoomOverlay(GimbalController* controller) {
    using topotek::ZoomDir;
    PanelBase* overlay = makeOverlay(controller, "zoomOverlay", "Zoom (giữ để chạy)");
    auto* row = overlay->row();
    for (const auto& [text, direction] : {std::pair{"Zoom +", ZoomDir::In}, std::pair{"Zoom -", ZoomDir::Out}}) {
        const QString name = text;
        const ZoomDir dir = direction;
        overlay->holdButton(row, name, [controller, name, dir] {
            controller->send(name, [dir](Gimbal& g) { return g.zoom(dir); });
        }, [controller] { controller->send("zoom dừng", [](Gimbal& g) { return g.zoom(ZoomDir::Stop); }); },
           "Nguồn ghi ngược nhau về vào/ra (ZMC 01/02); chưa đo trên máy.");
    }
    return overlay;
}

PanelBase* padOverlay(GimbalController* controller) {
    PanelBase* overlay = makeOverlay(controller, "padOverlay", "Joystick");
    auto* stick = new Joystick;
    stick->setToolTip("Kéo núm giữa hoặc giữ mũi tên để quay, nhả là dừng. Kéo vòng ngoài để chỉnh tốc độ. "
                      "Đơn vị tốc độ và chiều quay chưa đo trên máy.");
    static_cast<QVBoxLayout*>(overlay->layout())->addWidget(stick, 0, Qt::AlignCenter);
    auto* options = overlay->row();
    auto* invertYaw = new QCheckBox("đảo yaw");
    auto* invertPitch = new QCheckBox("đảo pitch");
    invertYaw->setObjectName("invertYaw");
    invertPitch->setObjectName("invertPitch");
    options->addWidget(invertYaw);
    options->addWidget(invertPitch);
    // Kéo lên mặc định gửi pitch âm: bản Python và ArduPilot coi pitch dương là xuống (PDF ghi ngược lại).
    QObject::connect(stick, &Joystick::moved, controller, [controller, invertYaw, invertPitch](int right, int up) {
        const int yaw = invertYaw->isChecked() ? -right : right;
        const int pitch = invertPitch->isChecked() ? up : -up;
        controller->send("rate", [=](Gimbal& g) { return yaw || pitch ? g.rate(yaw, pitch) : g.stop(); }, true);
    });
    QObject::connect(stick, &HoldButton::holdStopped, controller, [controller] {
        controller->send("stop", [](Gimbal& g) { return g.stop(); });
    });
    QObject::connect(controller, &GimbalController::releaseHoldsRequested, stick, &HoldButton::releaseHold);
    return overlay;
}

}  // namespace

ControlBar makeControlBar(GimbalController* controller, QTabWidget* tabs, const OpenTab& openTab) {
    QVBoxLayout* layout = nullptr;
    QFrame* bar = makeBarFrame(layout);
    ControlBar result{bar, {}, nullptr};

    // Mỗi lúc một bảng; bấm lại nút thì đóng. Đóng bảng cũng nhả mọi nút đang giữ trong đó.
    auto toggles = std::make_shared<QList<std::pair<QToolButton*, QWidget*>>>();
    const auto add = [&](const QString& name, const QString& text, theme::Glyph glyph, PanelBase* overlay) {
        auto* button = barButton(layout, name, text, glyph);
        button->setCheckable(true);
        toggles->append({button, overlay});
        result.overlays.append(overlay);
        QObject::connect(button, &QToolButton::clicked, bar, [toggles, overlay](bool open) {
            for (const auto& [other, widget] : *toggles) {
                if (widget != overlay && widget->objectName() != "padOverlay") {
                    other->setChecked(false);
                    widget->hide();
                }
            }
            overlay->setVisible(open);
        });
    };
    add("quickGimbal", "Gimbal", theme::Glyph::Gimbal, gimbalOverlay(controller, tabs));
    add("quickView", "Khung hình", theme::Glyph::View, viewOverlay(controller, tabs));
    add("quickZoom", "Zoom", theme::Glyph::Zoom, zoomOverlay(controller));
    add("quickFocus", "Focus", theme::Glyph::Focus, makeFocusOverlay(controller));
    add("quickCamera", "Camera", theme::Glyph::Camera, makeCameraOverlay(controller));
    add("quickPalette", "Bảng màu", theme::Glyph::Palette, paletteOverlay(controller, tabs));
    markFullModelOnly(bar->findChild<QToolButton*>("quickPalette"));
    auto* thermal = barButton(layout, "quickThermal", "Nhiệt/LRF", theme::Glyph::Thermal,
                              "Mở tab đo nhiệt và đo khoảng cách (laser)");
    QObject::connect(thermal, &QToolButton::clicked, bar, [openTab] { openTab("Thermal / Laser"); });
    markFullModelOnly(thermal);
    layout->addStretch(1);

    // Joystick bật tắt độc lập để vừa quay vừa zoom được.
    result.pad = padOverlay(controller);
    result.overlays.append(result.pad);
    auto* padButton = barButton(layout, "quickPad", "Joystick", theme::Glyph::Pad);
    padButton->setCheckable(true);
    QObject::connect(padButton, &QToolButton::clicked, result.pad, &QWidget::setVisible);
    return result;
}
