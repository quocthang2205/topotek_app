#include "video-widget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>

#include "theme.h"

namespace {

QRectF fittedRect(const QSize& widget, const QSize& frame) {
    const QSizeF size = QSizeF(frame).scaled(widget, Qt::KeepAspectRatio);
    return QRectF(QPointF((widget.width() - size.width()) / 2, (widget.height() - size.height()) / 2), size);
}

}  // namespace

VideoWidget::VideoWidget(QWidget* parent) : QWidget(parent), pipeline_(new VideoPipeline(this)) {
    setMinimumSize(320, 180);
    setPointPicking(true);
    connect(pipeline_, &VideoPipeline::frameReady, this, [this](const QImage& image) {
        frame_ = image;
        status_.clear();
        update();
    });
    connect(pipeline_, &VideoPipeline::statusChanged, this, [this](const QString& status) {
        status_ = status;
        frame_ = QImage();  // khung cũ đứng yên dễ bị đọc nhầm là hình hiện tại
        update();
    });
}

void VideoWidget::startRtsp(const QString& url) {
    // TCP: luồng 1080p cỡ 40 Mbit/s qua Wi-Fi bị mất gói khi đi UDP, hình vỡ tới keyframe kế tiếp.
    startPipeline("rtspsrc name=src protocols=tcp latency=200 ! application/x-rtp,media=video ! tee name=encoded "
                  "encoded. ! queue ! decodebin ! videoconvert ! video/x-raw,format=BGRx ! "
                  "appsink name=sink max-buffers=1 drop=true sync=false "
                  "encoded. ! queue ! appsink name=rtp sync=false async=false",
                  url);
}

void VideoWidget::startPipeline(const QString& description, const QString& location) {
    stopped_ = false;
    pipeline_->start(description, location);
}

void VideoWidget::stopVideo() {
    stopped_ = true;
    pipeline_->stop();
}

void VideoWidget::setPointPicking(bool on) {
    picking_ = on;
    if (on) {
        setToolTip("Bấm để đo nhiệt tại điểm (tpoint). Gửi tọa độ pixel của khung hình đã giải mã; hệ tọa độ "
                   "của gimbal chưa đo, có thể không khớp. Gói chỉ chứa x, y tới 999.");
    } else {
        setToolTip({});
    }
}

void VideoWidget::setFlipped(bool on) {
    flipped_ = on;
    update();
}

void VideoWidget::setClickToMove(bool on) {
    clickToMove_ = on;
    updateCursor();
}

void VideoWidget::setClickToTrack(bool on) {
    clickToTrack_ = on;
    updateCursor();
}

void VideoWidget::setTrackBox(const QRectF& box, bool seen) {
    trackBox_ = box;
    trackSeen_ = seen;
    update();
}

void VideoWidget::updateCursor() {
    setCursor(clickToMove_ || clickToTrack_ ? Qt::CrossCursor : Qt::ArrowCursor);
}

std::optional<QPoint> VideoWidget::mapToFrame(const QPointF& position, const QSize& widget, const QSize& frame) {
    if (frame.isEmpty() || widget.isEmpty()) {
        return std::nullopt;
    }
    const QRectF target = fittedRect(widget, frame);
    if (!target.contains(position)) {
        return std::nullopt;
    }
    const int x = static_cast<int>((position.x() - target.x()) * frame.width() / target.width());
    const int y = static_cast<int>((position.y() - target.y()) * frame.height() / target.height());
    return QPoint(std::clamp(x, 0, frame.width() - 1), std::clamp(y, 0, frame.height() - 1));
}

void VideoWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath corners;
    corners.addRoundedRect(QRectF(rect()), 10, 10);
    painter.setClipPath(corners);
    painter.fillRect(rect(), Qt::black);
    if (!frame_.isNull()) {
        const QRectF target = fittedRect(size(), frame_.size());
        if (flipped_) {
            painter.translate(target.center());
            painter.rotate(180);
            painter.translate(-target.center());
        }
        painter.drawImage(target, frame_);
        if (!trackBox_.isEmpty()) {
            painter.setPen(QPen(trackSeen_ ? QColor(0x3D, 0xDC, 0x84) : QColor(0xFF, 0xB3, 0x00), 2));
            painter.drawRect(QRectF(target.x() + trackBox_.x() * target.width(),
                                    target.y() + trackBox_.y() * target.height(),
                                    trackBox_.width() * target.width(), trackBox_.height() * target.height()));
        }
        return;
    }
    // Chưa có hình: biểu tượng mờ phía trên dòng trạng thái.
    painter.setOpacity(0.35);
    theme::icon(theme::Glyph::Link).paint(&painter, width() / 2 - 40, height() / 2 - 96, 80, 80);
    painter.setOpacity(1.0);
    painter.setPen(QColor(theme::kText));
    painter.drawText(rect().adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap, status_);
}

void VideoWidget::mousePressEvent(QMouseEvent* event) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPointF position = event->position();
#else
    const QPointF position = event->localPos();
#endif
    const auto point = mapToFrame(position, size(), frame_.size());
    if (clickToTrack_) {
        if (point && event->button() == Qt::LeftButton) {
            const QRectF target = fittedRect(size(), frame_.size());
            const QPointF shown((position.x() - target.x()) / target.width(),
                                (position.y() - target.y()) / target.height());
            emit trackPointClicked(flipped_ ? QPointF(1.0 - shown.x(), 1.0 - shown.y()) : shown);
        }
        return;
    }
    if (clickToMove_) {
        if (point && event->button() == Qt::LeftButton) {
            const QRectF target = fittedRect(size(), frame_.size());
            emit pictureClicked((position - target.center()) / target.width());
        }
        return;
    }
    if (picking_ && point) {
        // Gimbal nhận tọa độ theo khung hình nó gửi ra, không theo hình đã xoay trên màn hình.
        const QPoint opposite(frame_.width() - 1 - point->x(), frame_.height() - 1 - point->y());
        emit framePointClicked(flipped_ ? opposite : *point);
    }
}
