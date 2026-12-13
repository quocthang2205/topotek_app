// Pipeline GStreamer kết thúc bằng appsink, đưa khung hình về UI thread dưới dạng QImage.
// Lỗi video chỉ dừng pipeline và tự thử lại; không đụng tới kênh điều khiển.
#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QTimer>
#include <mutex>

typedef struct _GstElement GstElement;

class VideoPipeline : public QObject {
    Q_OBJECT

public:
    explicit VideoPipeline(QObject* parent = nullptr);
    ~VideoPipeline() override;

    // description phải có `appsink name=sink` nhận BGRx. location (nếu có) gán cho `name=src`:
    // gán bằng thuộc tính để địa chỉ người dùng nhập không lọt vào cú pháp pipeline.
    void start(const QString& description, const QString& location = {});
    void stop();
    bool isRunning() const { return pipeline_ != nullptr; }
    void setTimings(int retryMs, int stallMs);
    void submit(const QImage& image);  // gọi từ luồng của GStreamer

signals:
    void frameReady(const QImage& image);
    void statusChanged(const QString& status);

private:
    void launch();
    void fail(const QString& reason);
    void teardown();
    void checkBus();
    void deliver();

    GstElement* pipeline_ = nullptr;
    QString description_;
    QString location_;
    QTimer busTimer_;
    QTimer retryTimer_;
    QElapsedTimer sinceFrame_;
    int stallMs_ = 10000;  // lâu hơn timeout UDP 5 s của rtspsrc; chưa đo với máy thật
    std::mutex frameMutex_;
    QImage latest_;        // chỉ giữ khung mới nhất để UI chậm không làm dồn hàng đợi
    bool posted_ = false;
};
