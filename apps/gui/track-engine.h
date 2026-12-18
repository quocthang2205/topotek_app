// Chạy TargetTracker trên luồng riêng để hình và nút bấm không bị khựng. Mọi hàm chỉ gọi từ UI thread.
#pragma once

#include <QObject>
#include <QThread>

#include "target-tracker.h"

class TrackEngine : public QObject {
    Q_OBJECT

public:
    explicit TrackEngine(QObject* parent = nullptr);
    ~TrackEngine() override;

    void begin(const QImage& frame, const QPointF& centre, double size);
    // arrived: lúc app nhận khung. Bỏ qua khi khung trước chưa xử lý xong, để không dồn trễ.
    void submit(const QImage& frame, double arrived);
    void cancel();                     // kết quả đang tính dở sẽ không được phát nữa

signals:
    void began(const QString& problem);  // rỗng: đã nhận vật
    void updated(const TargetTracker::Result& result, double arrived);

private:
    QThread thread_;
    QObject* worker_;        // sống trên thread_, chỉ dùng làm chỗ nhận việc
    TargetTracker tracker_;  // chỉ thread_ đụng tới
    quint64 generation_ = 0;
    bool active_ = false;
    bool busy_ = false;
};
