// Vẽ video giữ tỉ lệ và đổi chỗ bấm trên widget sang pixel của khung hình đã giải mã.
#pragma once

#include <QImage>
#include <QWidget>
#include <optional>

#include "video-pipeline.h"

class VideoWidget : public QWidget {
    Q_OBJECT

public:
    explicit VideoWidget(QWidget* parent = nullptr);

    void startRtsp(const QString& url);
    void startPipeline(const QString& description, const QString& location = {});
    void stopVideo();
    VideoPipeline* pipeline() { return pipeline_; }
    QSize frameSize() const { return frame_.size(); }
    const QImage& frame() const { return frame_; }
    QString status() const { return status_; }
    bool isStopped() const { return stopped_; }  // chưa bật, hoặc đã bấm tắt

    void setPointPicking(bool on);  // tắt khi model không đo nhiệt được: bấm vào video không gửi gì
    void setFlipped(bool on);       // chỉ xoay hình hiển thị, không gửi gì lên gimbal
    bool isFlipped() const { return flipped_; }
    void setClickToMove(bool on);   // bật thì bấm vào hình phát pictureClicked thay cho framePointClicked
    void setClickToTrack(bool on);  // bật thì bấm vào hình phát trackPointClicked; ưu tiên hơn hai kiểu trên
    // Khung quanh vật đang bám, 0..1 trên khung hình gốc; rỗng thì không vẽ. seen: false vẽ màu báo mất dấu.
    void setTrackBox(const QRectF& box, bool seen);

    // nullopt: chưa có khung hình, hoặc bấm vào viền đen.
    static std::optional<QPoint> mapToFrame(const QPointF& position, const QSize& widget, const QSize& frame);

signals:
    void framePointClicked(const QPoint& point);
    // Lệch so với giữa hình ĐANG HIỂN THỊ (đã tính xoay), đơn vị là bề rộng hình; phải và xuống là dương.
    void pictureClicked(const QPointF& offset);
    // 0..1 trên khung hình GỐC của gimbal (đã bù xoay hiển thị), vì bộ bám chạy trên khung hình gốc.
    void trackPointClicked(const QPointF& position);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    VideoPipeline* pipeline_;
    QImage frame_;
    QString status_ = "video tắt";
    bool picking_ = true;
    bool flipped_ = false;
    void updateCursor();

    bool clickToMove_ = false;
    bool clickToTrack_ = false;
    QRectF trackBox_;
    bool trackSeen_ = false;
    bool stopped_ = true;
};
