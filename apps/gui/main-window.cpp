#include "main-window.h"

#include <arpa/inet.h>

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QTime>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "auto-connect.h"
#include "connection-bar.h"
#include "model-features.h"
#include "panels/panels.h"
#include "side-bars.h"
#include "stream-record-button.h"
#include "top-bar.h"
#include "touch-move.h"
#include "track-target.h"

namespace {

QPushButton* namedButton(const QString& name, const QString& text) {
    auto* button = new QPushButton(text);
    button->setObjectName(name);
    button->setAutoDefault(false);
    return button;
}

}  // namespace

// controller_ tạo trước mọi widget con để bị hủy trước chúng.
MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), controller_(new GimbalController(this)) {
    setWindowTitle("Topotek gimbal");
    video_ = new VideoWidget;
    tabs_ = new QTabWidget;
    const auto addTab = [this](QWidget* panel, const QString& title) {
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setWidget(panel);
        tabs_->addTab(scroll, title);
    };
    addTab(makeGimbalPanel(controller_), "Gimbal");
    addTab(makeLensPanel(controller_), "Lens");
    addTab(makeImagePanel(controller_), "Image");
    addTab(makeCapturePanel(controller_), "Capture");
    addTab(makeThermalLaserPanel(controller_, video_), "Thermal / Laser");
    addTab(makeNavPanel(controller_), "Nav");
    addTab(makeDiagnosticsPanel(controller_), "Diagnostics");

    drawer_ = tabs_;
    drawer_->setMinimumWidth(440);
    drawer_->hide();

    auto* messages = new QPlainTextEdit;
    messages->setObjectName("messages");
    messages->setReadOnly(true);
    messages->setMaximumBlockCount(500);
    messages->setFixedHeight(76);
    connect(controller_, &GimbalController::message, messages, [messages](const QString& text) {
        messages->appendPlainText(QTime::currentTime().toString("HH:mm:ss  ") + text);
    });

    const TopBar top = makeTopBar(controller_, video_);
    QWidget* connection = makeConnectionBar(controller_, ip_);
    top.connectionToggle->setChecked(true);
    connect(top.connectionToggle, &QToolButton::toggled, connection, &QWidget::setVisible);
    // Kết nối xong thì cất hàng kết nối cho video rộng ra; ngắt thì hiện lại.
    connect(controller_, &GimbalController::connectedChanged, top.connectionToggle,
            [toggle = top.connectionToggle](bool connected) { toggle->setChecked(!connected); });
    advanced_ = top.advancedToggle;
    connect(advanced_, &QToolButton::toggled, drawer_, &QWidget::setVisible);

    const OpenTab openTab = [this](const QString& title) { openAdvanced(title); };
    QWidget* recordBar = makeRecordBar(controller_, tabs_, openTab);
    const ControlBar control = makeControlBar(controller_, tabs_, openTab);
    QWidget* videoArea = buildVideoArea();
    auto* over = new QGridLayout(video_);
    over->setContentsMargins(12, 12, 12, 12);
    for (QWidget* overlay : control.overlays) {
        const bool pad = overlay == control.pad;
        over->addWidget(overlay, 0, 0, pad ? Qt::AlignLeft | Qt::AlignBottom : Qt::AlignRight | Qt::AlignTop);
    }

    over->addWidget(makeTouchMove(controller_, video_, videoArea->findChild<QPushButton*>("touchMove"),
                                  control.pad->findChild<QCheckBox*>("invertYaw"),
                                  control.pad->findChild<QCheckBox*>("invertPitch")),
                    0, 0, Qt::AlignLeft | Qt::AlignTop);
    over->addWidget(makeTrackTarget(controller_, video_, videoArea->findChild<QPushButton*>("trackTarget"),
                                    control.pad->findChild<QCheckBox*>("invertYaw"),
                                    control.pad->findChild<QCheckBox*>("invertPitch")),
                    0, 0, Qt::AlignLeft | Qt::AlignTop);
    // Cùng một ống kính: sửa ở bảng này thì bảng kia phải theo.
    for (const auto& [a, b] : {std::pair{"touchFov", "trackFov"}, std::pair{"touchZoom", "trackZoom"}}) {
        auto* one = video_->findChild<QDoubleSpinBox*>(a);
        auto* two = video_->findChild<QDoubleSpinBox*>(b);
        const auto changed = QOverload<double>::of(&QDoubleSpinBox::valueChanged);
        connect(one, changed, two, &QDoubleSpinBox::setValue);
        connect(two, changed, one, &QDoubleSpinBox::setValue);
    }

    auto* stage = new QHBoxLayout;
    stage->addWidget(recordBar);
    stage->addWidget(videoArea, 1);
    stage->addWidget(control.bar);
    stage->addWidget(drawer_);

    auto* central = new QWidget;
    auto* layout = new QVBoxLayout(central);
    layout->addWidget(top.widget);
    layout->addWidget(connection);
    layout->addLayout(stage, 1);
    layout->addWidget(messages);
    setCentralWidget(central);
    auto* model = connection->findChild<QComboBox*>("model");
    const auto applyModel = [this, model](int index) {
        setFullModelFeatures(index != 0);
        setWindowTitle("Topotek gimbal - " + model->currentText());
    };
    connect(model, QOverload<int>::of(&QComboBox::currentIndexChanged), this, applyModel);
    applyModel(model->currentIndex());
    autoConnect_ = installAutoConnect(top.autoConnect, controller_, connection->findChild<QPushButton*>("connect"),
                                      [this] {
                                          if (video_->isStopped()) {
                                              startVideo(0);
                                          }
                                      });
    resize(1280, 800);
}

void MainWindow::setFullModelFeatures(bool on) {
    for (QWidget* widget : findChildren<QWidget*>()) {
        if (widget->property(kFullModelOnly).toBool()) {
            widget->setVisible(on);
        }
    }
    for (int i = 0; i < tabs_->count(); ++i) {
        if (tabs_->tabText(i) == "Thermal / Laser") {
            tabs_->setTabVisible(i, on);
        }
    }
    auto* palette = findChild<QToolButton*>("quickPalette");
    if (!on && palette->isChecked()) {
        palette->click();  // đóng bảng màu đang mở
    }
    video_->setPointPicking(on);
}

void MainWindow::setAdvancedVisible(bool visible) {
    advanced_->setChecked(visible);
}

void MainWindow::openAdvanced(const QString& title) {
    for (int i = 0; i < tabs_->count(); ++i) {
        if (tabs_->tabText(i) == title) {
            tabs_->setCurrentIndex(i);
        }
    }
    setAdvancedVisible(true);
}

MainWindow::~MainWindow() {
    shutdown();  // trước khi Qt hủy các widget mà lệnh dừng còn dùng tới
}

QWidget* MainWindow::buildVideoArea() {
    auto* area = new QWidget;
    auto* layout = new QVBoxLayout(area);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(video_, 1);
    auto* row = new QHBoxLayout;
    auto* high = namedButton("video0", "Video 1080p");
    auto* low = namedButton("video1", "Video 640x360");
    auto* off = namedButton("videoOff", "Tắt video");
    row->addWidget(high);
    row->addWidget(low);
    row->addWidget(off);
    auto* flip = namedButton("flipVideo", "Xoay hình 180°");
    flip->setCheckable(true);
    flip->setToolTip("Chỉ xoay hình đang xem trong app. Ảnh, video trên thẻ nhớ và phần mềm khác không đổi.");
    row->addWidget(flip);
    // Không nhớ giữa các lần mở: chạm vào hình làm gimbal chuyển động nên phải bật có chủ ý.
    auto* touch = namedButton("touchMove", "Chạm để xoay");
    touch->setCheckable(true);
    touch->setToolTip("Bật rồi chạm một điểm trên hình: gimbal xoay để điểm đó về giữa. STOP để hủy.");
    row->addWidget(touch);
    auto* track = namedButton("trackTarget", "Bám mục tiêu");
    track->setCheckable(true);
    track->setToolTip("Bật rồi chạm vào vật: app bám vật trong video và quay gimbal theo. STOP để dừng.");
    row->addWidget(track);
    // Một lần chạm chỉ được có một nghĩa.
    connect(touch, &QPushButton::toggled, track, [track](bool on) { if (on) track->setChecked(false); });
    connect(track, &QPushButton::toggled, touch, [touch](bool on) { if (on) touch->setChecked(false); });
    auto* record = namedButton("recordStream", "Ghi stream");
    record->setCheckable(true);
    record->setToolTip("Ghi video đang nhận (kèm chữ OSD của camera) ra file .mkv trên máy tính. Không cần thẻ nhớ.");
    row->addWidget(record);
    layout->addLayout(row);
    installStreamRecord(record, video_->pipeline(), controller_);
    connect(flip, &QPushButton::toggled, video_, &VideoWidget::setFlipped);
    connect(high, &QPushButton::clicked, this, [this] { startVideo(0); });
    connect(low, &QPushButton::clicked, this, [this] { startVideo(1); });
    connect(off, &QPushButton::clicked, video_, &VideoWidget::stopVideo);
    return area;
}

void MainWindow::startVideo(int stream) {
    const QString ip = ip_->text().trimmed();
    in_addr address{};
    if (::inet_pton(AF_INET, ip.toStdString().c_str(), &address) != 1) {
        controller_->postMessage("video: địa chỉ IPv4 không hợp lệ: " + ip);
        return;
    }
    video_->startRtsp(QString("rtsp://%1:554/stream=%2").arg(ip).arg(stream));
}

void MainWindow::shutdown() {
    autoConnect_->stop();  // không để nó mở lại liên kết trong lúc đóng
    controller_->disconnectDevice();  // dừng gimbal trước: tắt video có thể mất thời gian
    video_->stopVideo();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    shutdown();
    event->accept();
}
