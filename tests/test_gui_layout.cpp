// Bố cục chính: nút nhanh gửi đúng lệnh, không gì tự gửi, STOP luôn thấy, bảng phủ không lọt chuột.
#include <QAbstractButton>
#include <QLabel>
#include <QToolButton>

#include "gui_rig.h"
#include "test_support.h"
#include "theme.h"

using test::GuiRig;

namespace {

QAbstractButton* quick(GuiRig& rig, const char* name) {
    return rig.window.findChild<QAbstractButton*>(name);
}

QAbstractButton* inOverlay(GuiRig& rig, const char* overlay, const QString& text) {
    for (QAbstractButton* button : rig.window.findChild<QWidget*>(overlay)->findChildren<QAbstractButton*>()) {
        if (button->text() == text) {
            return button;
        }
    }
    throw std::runtime_error(("no overlay button " + text).toStdString());
}

}  // namespace

TEST_CASE(visibleOnlyModelHidesThermalFeaturesAndVideoClicksSendNothing) {
    test::app();
    MainWindow fresh;  // không qua GuiRig để thấy đúng mặc định của app
    CHECK_EQ(fresh.findChild<QComboBox*>("model")->currentText().toStdString(), std::string("KHY10S90"));
    GuiRig rig;
    rig.window.findChild<QComboBox*>("model")->setCurrentIndex(0);
    for (const char* name : {"quickPalette", "quickThermal", "quickSnapBoth"}) {
        CHECK(!quick(rig, name)->isVisible());
    }
    CHECK(quick(rig, "quickSnap")->isVisible());
    for (int i = 0; i < rig.window.tabs()->count(); ++i) {
        CHECK_EQ(rig.window.tabs()->isTabVisible(i), rig.window.tabs()->tabText(i) != "Thermal / Laser");
    }
    rig.connectGimbal();
    QImage image(640, 360, QImage::Format_RGB32);
    image.fill(Qt::black);
    emit rig.window.video()->pipeline()->frameReady(image);
    const std::size_t before = rig.settledCount();
    QTest::mouseClick(rig.window.video(), Qt::LeftButton);
    QTest::qWait(150);
    CHECK_EQ(rig.received().size(), before);
}

TEST_CASE(everyQuickButtonFindsItsCommand) {
    GuiRig rig;
    for (const char* name : {"quickSettings", "quickSd", "quickSnap", "quickRecOn", "quickRecOff", "quickGimbal",
                             "quickView", "quickZoom", "quickFocus", "quickCamera", "quickPalette", "quickThermal",
                             "quickPad"}) {
        CHECK(quick(rig, name) != nullptr && quick(rig, name)->isEnabled());
    }
    for (const char* overlay : {"gimbalOverlay", "viewOverlay", "zoomOverlay", "paletteOverlay", "padOverlay", "focusOverlay",
                                "cameraOverlay"}) {
        QWidget* widget = rig.window.findChild<QWidget*>(overlay);
        CHECK(!widget->isVisible());
        for (QAbstractButton* button : widget->findChildren<QAbstractButton*>()) {
            CHECK(button->isEnabled());
        }
    }
}

TEST_CASE(openingPanelsSendsNothing) {
    GuiRig rig;
    rig.connectGimbal();
    for (const char* name : {"quickSettings", "quickGimbal", "quickView", "quickZoom", "quickFocus", "quickCamera",
                             "quickPalette", "quickThermal", "quickPad"}) {
        quick(rig, name)->click();
    }
    QTest::qWait(200);
    CHECK_EQ(rig.received().size(), std::size_t{0});
}

TEST_CASE(quickButtonsSendTheSameCommandsAsTheTabs) {
    GuiRig rig;
    rig.window.setAdvancedVisible(false);
    rig.connectGimbal();
    const auto sends = [&](QAbstractButton* button, const char* expected) {
        const std::size_t before = rig.settledCount();
        button->click();
        CHECK(rig.sawSince(before, expected));
    };
    sends(inOverlay(rig, "gimbalOverlay", "Home"), "PTZ 05");
    sends(inOverlay(rig, "viewOverlay", "PiP 2"), "PIP 02");
    sends(inOverlay(rig, "paletteOverlay", "3"), "IMG 03");
    sends(quick(rig, "quickSd"), "SDC");
    sends(quick(rig, "quickRecOn"), "REC 01");
    sends(quick(rig, "quickSnap"), "CAP");
    CHECK(test::pumpUntil([&] { return !rig.window.controller()->isBusy(); }, 8000));
}

TEST_CASE(focusAndCameraButtonsSendTheDocumentedFrames) {
    GuiRig rig;
    rig.connectGimbal();
    const auto sends = [&](QAbstractButton* button, const char* expected) {
        const std::size_t before = rig.settledCount();
        button->click();
        CHECK(rig.sawSince(before, expected));
    };
    sends(inOverlay(rig, "focusOverlay", "Tự động"), "FCC 10");
    sends(inOverlay(rig, "focusOverlay", "Chỉnh tay"), "FCC 11");
    rig.window.findChild<QComboBox*>("cameraAWB")->setCurrentIndex(5);
    sends(rig.window.findChild<QAbstractButton*>("applyAWB"), "AWB 05");
    sends(rig.window.findChild<QAbstractButton*>("applyEVS"), "EVS 03");  // mặc định là 0 EV
    rig.window.findChild<QComboBox*>("cameraISO")->setCurrentIndex(3);
    sends(rig.window.findChild<QAbstractButton*>("applyISO"), "ISO 03");
    sends(rig.window.findChild<QAbstractButton*>("applyPIC"), "PIC 00");
    sends(rig.window.findChild<QAbstractButton*>("applyVID"), "VID 01");
    sends(inOverlay(rig, "cameraOverlay", "Menu"), "MNU 06");
    sends(inOverlay(rig, "cameraOverlay", "Xuống"), "MNU 02");
}

TEST_CASE(recordBarShowsRealCardAndRecordingStatesAndResets) {
    topotek::fake::Options options;
    options.model.noRecordFeedback = true;
    GuiRig rig(options);
    rig.connectGimbal();
    quick(rig, "quickRecOn")->click();
    CHECK(test::pumpUntil([&] { return !rig.window.controller()->isBusy(); }, 8000));
    CHECK_EQ(rig.window.findChild<QLabel*>("quickCardState")->text().toStdString(), std::string("Thẻ TF: có"));
    CHECK_EQ(rig.window.findChild<QLabel*>("quickRecordState")->text().toStdString(), std::string("Quay: đang quay"));
    rig.window.findChild<QPushButton*>("disconnect")->click();
    CHECK_EQ(rig.window.findChild<QLabel*>("quickCardState")->text().toStdString(), std::string("Thẻ TF: chưa biết"));
    CHECK_EQ(rig.window.findChild<QLabel*>("quickRecordState")->text().toStdString(), std::string("Quay: chưa biết"));
}

TEST_CASE(guiBlocksRecordAndSnapWhenGimbalReportsNoCardButSendsStop) {
    topotek::fake::Options options;
    options.model.noCard = true;
    GuiRig rig(options);
    rig.connectGimbal();
    quick(rig, "quickRecOn")->click();
    CHECK(test::pumpUntil([&] { return !rig.window.controller()->isBusy(); }, 8000));
    CHECK_EQ(rig.fake.received().empty(), false);
    CHECK(!rig.sawSince(0, "REC 01", 100));
    CHECK_EQ(rig.window.findChild<QLabel*>("quickCardState")->text().toStdString(), std::string("Thẻ TF: không có"));
    quick(rig, "quickSnap")->click();
    CHECK(test::pumpUntil([&] { return !rig.window.controller()->isBusy(); }, 8000));
    CHECK(!rig.sawSince(0, "CAP", 100));
    const std::size_t before = rig.settledCount();
    quick(rig, "quickRecOff")->click();
    CHECK(rig.sawSince(before, "REC 00"));
}

TEST_CASE(jogButtonsSendPtzWhileHeldAndStopOnRelease) {
    GuiRig rig;
    rig.connectGimbal();
    for (const auto& [name, expected] : {std::pair{"Lên", "PTZ 01"}, std::pair{"Xuống", "PTZ 02"},
                                         std::pair{"Trái", "PTZ 03"}, std::pair{"Phải", "PTZ 04"}}) {
        QAbstractButton* button = inOverlay(rig, "gimbalOverlay", name);
        if (!button->isVisible()) {
            quick(rig, "quickGimbal")->click();
        }
        const std::size_t before = rig.settledCount();
        QTest::mousePress(button, Qt::LeftButton);
        CHECK(rig.sawSince(before, expected));
        CHECK(!rig.sawSince(before, "PTZ 00", 150));  // còn giữ thì chưa được dừng
        QTest::mouseRelease(button, Qt::LeftButton);
        CHECK(rig.sawSince(before, "PTZ 00"));
    }
}

TEST_CASE(flipButtonRotatesThePictureAndClickCoordinatesButSendsNothing) {
    GuiRig rig;  // model có nhiệt: bấm vào video phát ra tọa độ
    rig.connectGimbal();
    VideoWidget* video = rig.window.video();
    QImage image(640, 360, QImage::Format_RGB32);
    image.fill(Qt::blue);
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width() / 2; ++x) {
            image.setPixel(x, y, qRgb(255, 0, 0));
        }
    }
    emit video->pipeline()->frameReady(image);
    QTest::qWait(150);  // bố cục đổi sau khi kết nối; tính điểm bấm theo kích thước lúc bấm
    const auto leftOfCentre = [video] { return QPoint(video->width() / 2 - 30, video->height() / 2); };
    const auto colourAtLeft = [&] { return video->grab().toImage().pixelColor(leftOfCentre()); };
    QPoint clicked;
    QObject::connect(video, &VideoWidget::framePointClicked, video, [&clicked](const QPoint& point) { clicked = point; });
    CHECK(colourAtLeft() == QColor(Qt::red));
    QTest::mouseClick(video, Qt::LeftButton, {}, leftOfCentre());
    const QPoint upright = clicked;

    const QSize size = video->size();
    const std::size_t before = rig.settledCount();
    quick(rig, "flipVideo")->click();
    QTest::qWait(150);
    CHECK(video->size() == size);
    CHECK_EQ(rig.received().size(), before);
    CHECK(colourAtLeft() == QColor(Qt::blue));
    QTest::mouseClick(video, Qt::LeftButton, {}, leftOfCentre());
    CHECK_EQ(clicked.x(), 639 - upright.x());
    CHECK_EQ(clicked.y(), 359 - upright.y());
}

TEST_CASE(cameraPanelHidesWhatKhy10s90IgnoresAndKeepsDayNight) {
    GuiRig rig;
    rig.window.findChild<QComboBox*>("model")->setCurrentIndex(0);
    rig.connectGimbal();
    quick(rig, "quickCamera")->click();
    for (const char* name : {"applyAWB", "applyEVS"}) {
        CHECK(!rig.window.findChild<QAbstractButton*>(name)->isVisible());
    }
    CHECK(!inOverlay(rig, "cameraOverlay", "Menu")->isVisible());
    for (const auto& [name, expected] : {std::pair{"Đêm (đen trắng)", "IRC 01"}, std::pair{"Ngày (màu)", "IRC 00"}}) {
        QAbstractButton* button = inOverlay(rig, "cameraOverlay", name);
        CHECK(button->isVisible());
        const std::size_t before = rig.settledCount();
        button->click();
        CHECK(rig.sawSince(before, expected));
    }
}

TEST_CASE(stopStaysReachableWithEverythingCollapsed) {
    GuiRig rig;
    rig.connectGimbal();
    rig.window.setAdvancedVisible(false);
    auto* stop = rig.window.findChild<QPushButton*>("stopAll");
    CHECK(stop->isVisible() && stop->isEnabled());
    CHECK(!rig.window.findChild<QWidget*>("transport")->isVisible());  // hàng kết nối tự cất
    const std::size_t before = rig.settledCount();
    GuiRig::click(stop);
    CHECK(rig.sawSince(before, "PTZ 00"));
}

TEST_CASE(clickingAnOverlayDoesNotPickAVideoPoint) {
    GuiRig rig;
    QImage image(640, 360, QImage::Format_RGB32);
    image.fill(Qt::black);
    emit rig.window.video()->pipeline()->frameReady(image);
    int picks = 0;
    QObject::connect(rig.window.video(), &VideoWidget::framePointClicked, [&picks] { ++picks; });
    quick(rig, "quickGimbal")->click();
    QWidget* overlay = rig.window.findChild<QWidget*>("gimbalOverlay");
    QTest::mouseClick(overlay, Qt::LeftButton, Qt::NoModifier, QPoint(2, 2));
    CHECK_EQ(picks, 0);
}

// Chỉ chạy khi cần xem bố cục: đặt TOPOTEK_SHOT là thư mục nhận ảnh chụp cửa sổ.
TEST_CASE(savesScreenshotsWhenAsked) {
    const QString folder = qEnvironmentVariable("TOPOTEK_SHOT");
    if (folder.isEmpty()) {
        return;
    }
    test::app();
    theme::apply(*qApp);
    GuiRig rig;
    rig.window.findChild<QComboBox*>("model")->setCurrentIndex(0);
    rig.window.setAdvancedVisible(false);
    rig.window.resize(1280, 800);
    QTest::qWait(100);
    CHECK(rig.window.grab().save(folder + "/start.png"));
    rig.connectGimbal();
    quick(rig, "quickGimbal")->click();
    quick(rig, "quickPad")->click();
    quick(rig, "touchMove")->click();
    QTest::qWait(600);
    CHECK(rig.window.grab().save(folder + "/connected.png"));
    rig.window.setAdvancedVisible(true);
    quick(rig, "quickSettings")->click();  // mở tab Image
    QTest::qWait(100);
    CHECK(rig.window.grab().save(folder + "/advanced.png"));
}
