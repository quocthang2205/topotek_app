#include "top-bar.h"

#include <QElapsedTimer>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <memory>

#include "theme.h"

namespace {

constexpr int kRefreshMs = 500;
constexpr qint64 kRecentReplyMs = 3000;  // chỉ để đổi màu chấm, không phải tiêu chí đường truyền

struct LinkWatch {
    std::uint64_t received = 0;
    QElapsedTimer sinceReply;
};

QString dotted(const char* color, const QString& text) {
    return QString("<span style='color:%1'>&#9679;</span> %2").arg(color, text.toHtmlEscaped());
}

// Chỉ báo theo gói đã nhận thật: mở được cổng chưa chứng tỏ gimbal đang trả lời.
QString linkText(GimbalController* controller, LinkWatch& watch) {
    if (!controller->isConnected()) {
        watch = {};
        return dotted(theme::kDanger, "chưa kết nối");
    }
    const std::uint64_t received = controller->stats().received;
    if (received != watch.received) {
        watch.received = received;
        watch.sinceReply.start();
    }
    const QString link = controller->linkName();
    if (!watch.sinceReply.isValid()) {
        return dotted(theme::kMuted, link + " đã mở, chưa có phản hồi");
    }
    const qint64 age = watch.sinceReply.elapsed();
    return dotted(age < kRecentReplyMs ? theme::kGood : theme::kMuted,
                  QString("%1: phản hồi %2 s trước").arg(link).arg(age / 1000));
}

QToolButton* toggle(const QString& name, const QString& text, theme::Glyph glyph, const QString& tip) {
    auto* button = new QToolButton;
    button->setObjectName(name);
    button->setText(text);
    button->setIcon(theme::icon(glyph));
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setCheckable(true);
    button->setToolTip(tip);
    return button;
}

}  // namespace

TopBar makeTopBar(GimbalController* controller, VideoWidget* video) {
    auto* bar = new QFrame;
    bar->setObjectName("card");
    auto* layout = new QHBoxLayout(bar);
    auto* name = new QLabel(QString("<span style='color:%1'>&#9670;</span> <b>Topotek Gimbal</b>").arg(theme::kAccent));
    name->setStyleSheet("font-size: 18px;");
    auto* link = new QLabel;
    link->setObjectName("linkState");
    auto* stream = new QLabel;
    stream->setObjectName("videoState");
    auto* connection = toggle("connectionToggle", "Kết nối", theme::Glyph::Link, "Hiện/ẩn hàng kết nối");
    auto* advanced = toggle("advancedToggle", "Nâng cao", theme::Glyph::Sliders, "Hiện/ẩn đầy đủ các lệnh");
    auto* automatic = toggle("autoConnect", "Tự kết nối", theme::Glyph::Link,
                             "Mở liên kết và video ngay khi mở app, rồi hỏi gimbal mỗi 2 s (chỉ đọc).");
    auto* stop = new QPushButton("STOP");
    stop->setObjectName("stopAll");
    stop->setAutoDefault(false);
    stop->setToolTip("Dừng gimbal (kể cả goto/bench đang chạy), ống kính và laser.");
    QObject::connect(stop, &QPushButton::clicked, controller, &GimbalController::stopAll);

    layout->addWidget(name);
    layout->addStretch(1);
    layout->addWidget(link);
    layout->addSpacing(16);
    layout->addWidget(stream);
    layout->addSpacing(16);
    layout->addWidget(automatic);
    layout->addWidget(connection);
    layout->addWidget(advanced);
    layout->addWidget(stop);

    auto watch = std::make_shared<LinkWatch>();
    const auto refresh = [controller, video, link, stream, watch] {
        link->setText(linkText(controller, *watch));
        const bool live = video->status().isEmpty() && !video->frameSize().isEmpty();
        stream->setText(dotted(live ? theme::kGood : theme::kMuted,
                               live ? QString("video %1x%2").arg(video->frameSize().width())
                                          .arg(video->frameSize().height())
                                    : QString("chưa có video")));
    };
    auto* timer = new QTimer(bar);
    QObject::connect(timer, &QTimer::timeout, bar, refresh);
    QObject::connect(controller, &GimbalController::connectedChanged, bar, refresh);
    timer->start(kRefreshMs);
    refresh();
    return {bar, connection, advanced, automatic};
}
