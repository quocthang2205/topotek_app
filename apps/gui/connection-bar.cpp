#include "connection-bar.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>

#include "topotek/udp_transport.h"

namespace {

QSpinBox* portBox(const QString& name, int low, int value) {
    auto* box = new QSpinBox;
    box->setObjectName(name);
    box->setRange(low, 65535);
    box->setValue(value);
    return box;
}

QPushButton* namedButton(const QString& name, const QString& text) {
    auto* button = new QPushButton(text);
    button->setObjectName(name);
    button->setAutoDefault(false);
    return button;
}

}  // namespace

QWidget* makeConnectionBar(GimbalController* controller, QLineEdit*& ip) {
    const topotek::UdpConfig defaults;
    auto* bar = new QFrame;
    bar->setObjectName("card");
    auto* layout = new QHBoxLayout(bar);
    auto* transport = new QComboBox;
    transport->setObjectName("transport");
    transport->addItems({"UDP", "Serial"});
    ip = new QLineEdit(QString::fromStdString(defaults.deviceIp));
    ip->setObjectName("ip");
    ip->setToolTip("Địa chỉ gimbal cho UDP và video RTSP");
    auto* port = portBox("port", 1, defaults.devicePort);
    auto* localPort = portBox("localPort", 0, defaults.localPort);
    localPort->setToolTip("0: hệ điều hành tự chọn");
    // Không điền sẵn cổng nào: /dev/ttyUSB0 có thể đang là flight controller.
    auto* serial = new QLineEdit;
    serial->setObjectName("serialDevice");
    serial->setPlaceholderText("/dev/ttyUSB0");
    serial->setEnabled(false);
    // Model quyết định phần nào của giao diện được hiện.
    auto* model = new QComboBox;
    model->setObjectName("model");
    model->addItems({"KHY10S90", "Có nhiệt / laser"});
    auto* connectButton = namedButton("connect", "Kết nối");
    auto* disconnectButton = namedButton("disconnect", "Ngắt");
    auto* state = new QLabel("chưa kết nối");
    for (QWidget* widget : {static_cast<QWidget*>(new QLabel("model")), static_cast<QWidget*>(model),
                            static_cast<QWidget*>(transport), static_cast<QWidget*>(new QLabel("IP")),
                            static_cast<QWidget*>(ip), static_cast<QWidget*>(new QLabel("port")),
                            static_cast<QWidget*>(port), static_cast<QWidget*>(new QLabel("local")),
                            static_cast<QWidget*>(localPort), static_cast<QWidget*>(new QLabel("serial")),
                            static_cast<QWidget*>(serial), static_cast<QWidget*>(connectButton),
                            static_cast<QWidget*>(disconnectButton), static_cast<QWidget*>(state)}) {
        layout->addWidget(widget);
    }
    layout->addStretch(1);

    QObject::connect(transport, &QComboBox::currentTextChanged, bar, [=](const QString& kind) {
        const bool useSerial = kind == "Serial";
        serial->setEnabled(useSerial);
        port->setEnabled(!useSerial);
        localPort->setEnabled(!useSerial);
    });
    const QLineEdit* address = ip;
    QObject::connect(connectButton, &QPushButton::clicked, controller, [=] {
        if (transport->currentText() == "Serial") {
            controller->connectSerial(serial->text().trimmed());
        } else {
            controller->connectUdp(address->text().trimmed(), static_cast<quint16>(port->value()),
                                   static_cast<quint16>(localPort->value()));
        }
    });
    QObject::connect(disconnectButton, &QPushButton::clicked, controller, &GimbalController::disconnectDevice);
    QObject::connect(controller, &GimbalController::connectedChanged, state, [=](bool connected) {
        state->setText(connected ? "đã mở " + controller->linkName() : QString("chưa kết nối"));
    });
    return bar;
}
