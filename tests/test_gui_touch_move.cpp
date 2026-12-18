// Chạm để xoay: mặc định tắt, đổi điểm chạm ra góc quanh góc hiện tại, STOP hủy được.
#include <cmath>
#include <cstdint>
#include <QCheckBox>
#include <QDoubleSpinBox>

#include "gui_rig.h"
#include "test_support.h"

namespace {

using test::GuiRig;

constexpr double kFovDeg = 61.5;

struct Target {
    double yaw;
    double pitch;
};

QPushButton* button(GuiRig& rig, const char* name) {
    return rig.window.findChild<QPushButton*>(name);
}

// Model chỉ ảnh thường, đã nối, có một khung 16:9 và bố cục đã yên.
void prepare(GuiRig& rig) {
    rig.window.findChild<QComboBox*>("model")->setCurrentIndex(0);
    rig.connectGimbal();
    QImage image(640, 360, QImage::Format_RGB32);
    image.fill(Qt::black);
    emit rig.window.video()->pipeline()->frameReady(image);
    QTest::qWait(150);
}

// Chạm tại (x, y) tính theo bề rộng hình, gốc ở giữa hình; phải và xuống là dương.
void tap(GuiRig& rig, double x, double y) {
    VideoWidget* video = rig.window.video();
    const QSizeF picture = QSizeF(640, 360).scaled(video->size(), Qt::KeepAspectRatio);
    const QPointF point(video->width() / 2.0 + x * picture.width(), video->height() / 2.0 + y * picture.width());
    QTest::mouseClick(video, Qt::LeftButton, {}, point.toPoint());
}

double expected(double offset) {
    const double focal = 0.5 / std::tan(kFovDeg * M_PI / 360.0);
    return std::atan(offset / focal) * 180.0 / M_PI;
}

// Gói GIM: yaw(4 hex) tốc độ(2) pitch(4) tốc độ(2), góc là số có dấu, đơn vị 0.01 độ.
std::optional<Target> moveSince(GuiRig& rig, std::size_t from, int limitMs = 3000) {
    if (!rig.sawSince(from, "GIM ", limitMs)) {
        return std::nullopt;
    }
    const auto all = rig.received();
    for (std::size_t i = from; i < all.size(); ++i) {
        if (all[i].rfind("GIM ", 0) == 0) {
            const auto angle = [&](std::size_t at) {
                return static_cast<std::int16_t>(std::stoi(all[i].substr(at, 4), nullptr, 16)) / 100.0;
            };
            return Target{angle(4), angle(10)};
        }
    }
    return std::nullopt;
}

}  // namespace

TEST_CASE(offByDefaultATapSendsNothing) {
    GuiRig rig;
    prepare(rig);
    CHECK(!button(rig, "touchMove")->isChecked());
    CHECK(!rig.window.findChild<QWidget*>("touchOverlay")->isVisible());
    const std::size_t before = rig.settledCount();
    tap(rig, 0.25, 0.1);
    QTest::qWait(300);
    CHECK_EQ(rig.received().size(), before);
}

TEST_CASE(aTapMovesByTheAngleOfThatPoint) {
    GuiRig rig;
    prepare(rig);
    button(rig, "touchMove")->click();
    const std::size_t before = rig.settledCount();
    tap(rig, 0.25, -0.14);  // phải và lên
    const auto move = moveSince(rig, before);
    CHECK(move.has_value());
    CHECK(std::abs(move->yaw - expected(0.25)) < 0.3);
    // Lên trên là pitch âm. Điểm nằm lệch ngang thì góc ngẩng nhỏ hơn điểm cùng độ cao ở giữa hình.
    const double slope = std::tan(expected(-0.14) * 3.14159265358979 / 180.0);
    const double aside = std::cos(expected(0.25) * 3.14159265358979 / 180.0);
    CHECK(std::abs(move->pitch - std::atan(slope * aside) * 180.0 / 3.14159265358979) < 0.3);
}

TEST_CASE(zoomShrinksTheStepAndInvertBoxesFlipIt) {
    GuiRig rig;
    prepare(rig);
    button(rig, "touchMove")->click();
    rig.window.findChild<QDoubleSpinBox*>("touchZoom")->setValue(10);
    rig.window.findChild<QCheckBox*>("invertYaw")->setChecked(true);
    rig.window.findChild<QCheckBox*>("invertPitch")->setChecked(true);
    const std::size_t before = rig.settledCount();
    tap(rig, 0.25, -0.14);
    const auto move = moveSince(rig, before);
    CHECK(move.has_value());
    CHECK(move->yaw < -1.0 && move->yaw > -2.0);    // khoảng 15° / 10
    CHECK(move->pitch > 0.5 && move->pitch < 1.2);
}

TEST_CASE(theSamePlaceOnAFlippedPictureSendsTheSameMove) {
    GuiRig rig;
    prepare(rig);
    button(rig, "flipVideo")->click();
    button(rig, "touchMove")->click();
    const std::size_t before = rig.settledCount();
    tap(rig, 0.25, 0.0);
    const auto move = moveSince(rig, before);
    CHECK(move.has_value());
    CHECK(move->yaw > 0);  // tính theo hình người dùng thấy, không theo khung gốc
}

TEST_CASE(stopRightAfterATapCancelsTheMove) {
    GuiRig rig;
    prepare(rig);
    button(rig, "touchMove")->click();
    const std::size_t before = rig.settledCount();
    tap(rig, 0.25, 0.1);
    button(rig, "stopAll")->click();  // trước khi kết quả đọc góc về tới luồng giao diện
    CHECK(!moveSince(rig, before, 700).has_value());
}

TEST_CASE(centreTapAndThermalPickingStayQuiet) {
    GuiRig rig;  // model đầy đủ: bấm vào hình bình thường sẽ đo nhiệt
    rig.connectGimbal();
    QImage image(640, 360, QImage::Format_RGB32);
    image.fill(Qt::black);
    emit rig.window.video()->pipeline()->frameReady(image);
    QTest::qWait(150);
    button(rig, "touchMove")->click();
    std::size_t before = rig.settledCount();
    tap(rig, 0.0, 0.0);
    QTest::qWait(300);
    CHECK_EQ(rig.received().size(), before);
    tap(rig, 0.2, 0.0);
    CHECK(moveSince(rig, before).has_value());
    CHECK(!rig.sawSince(before, "TMP", 200));
    button(rig, "touchMove")->click();  // tắt
    before = rig.settledCount();
    tap(rig, 0.2, 0.0);
    CHECK(!moveSince(rig, before, 400).has_value());
}
