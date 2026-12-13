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
    QString status() const { return status_; }
    bool isStopped() const { return stopped_; }  // chưa bật, hoặc đã bấm tắt

    void setPointPicking(bool on);  // tắt khi model không đo nhiệt được: bấm vào video không gửi gì
    void setFlipped(bool on);       // chỉ xoay hình hiển thị, không gửi gì lên gimbal
    void setClickToMove(bool on);   // bật thì bấm vào hình phát pictureClicked thay cho framePointClicked

    // nullopt: chưa có khung hình, hoặc bấm vào viền đen.
    static std::optional<QPoint> mapToFrame(const QPointF& position, const QSize& widget, const QSize& frame);

signals:
    void framePointClicked(const QPoint& point);
    // Lệch so với giữa hình ĐANG HIỂN THỊ (đã tính xoay), đơn vị là bề rộng hình; phải và xuống là dương.
    void pictureClicked(const QPointF& offset);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    VideoPipeline* pipeline_;
    QImage frame_;
    QString status_ = "video tắt";
    bool picking_ = true;
    bool flipped_ = false;
    bool clickToMove_ = false;
    bool stopped_ = true;
};
