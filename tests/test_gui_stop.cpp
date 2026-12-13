// STOP dừng cả ống kính; ngắt kết nối tắt laser đã enable.
#include "gui_rig.h"
#include "test_support.h"

using test::GuiRig;

TEST_CASE(stopAlsoStopsTheLensAfterTheButtonsWereReleased) {
    GuiRig rig;
    rig.connectGimbal();
    auto* hold = static_cast<HoldButton*>(rig.button("Lens", "Giữ DZoom lên"));
    QSpinBox* camera = nullptr;
    for (QSpinBox* box : hold->parentWidget()->findChildren<QSpinBox*>()) {
        camera = box->maximum() == 9 ? box : camera;
    }
    CHECK(camera != nullptr);
    camera->setValue(3);
    std::size_t before = rig.settledCount();
    QTest::mousePress(hold, Qt::LeftButton);
    CHECK(rig.sawSince(before, "DZM 30C"));
    QTest::mouseRelease(hold, Qt::LeftButton);
    CHECK(rig.sawSince(before, "DZM 30E"));
    camera->setValue(5);  // STOP phải nhớ camera đã giữ, không theo ô cam hiện tại

    before = rig.settledCount();
    GuiRig::click(rig.window.findChild<QPushButton*>("stopAll"));
    for (const char* stop : {"PTZ 00", "LRF 00", "ZMC 00", "FCC 00", "APC 00", "DZM 30E"}) {
        if (!rig.sawSince(before, stop, 1000)) {
            test::fail(__FILE__, __LINE__, std::string("STOP did not send ") + stop);
        }
    }
    for (const auto& packet : rig.received()) {
        CHECK(packet != "DZM 50E");
    }
}

TEST_CASE(disconnectTurnsOffAnEnabledLaser) {
    GuiRig rig;
    rig.connectGimbal();
    GuiRig::click(rig.button("Thermal / Laser", "LRF enable"));
    CHECK(rig.sawSince(0, "LRF 01"));
    const std::size_t before = rig.settledCount();
    GuiRig::click(rig.window.findChild<QPushButton*>("disconnect"));
    CHECK(rig.sawSince(before, "LRF 00"));
}
