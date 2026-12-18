// Bám một vật qua các khung hình bằng OpenCV, không đụng tới gimbal hay widget.
// Tọa độ vào và ra là 0..1 trên khung hình gốc, gốc ở góc trên trái.
#pragma once

#include <QImage>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <memory>

class TargetTracker {
public:
    enum class State {
        Tracking,
        Hidden,  // không nhận ra vật (bị che, ra khỏi hình): box là chỗ thấy lần cuối, vẫn tìm tiếp mãi
        Lost,    // chưa chọn vật nào, hoặc OpenCV lỗi
    };
    struct Result {
        State state = State::Lost;
        QRectF box;
        double score = 0;  // độ giống với vật đã chọn, 1 là giống hệt
    };

    TargetTracker();
    ~TargetTracker();
    TargetTracker(const TargetTracker&) = delete;
    TargetTracker& operator=(const TargetTracker&) = delete;

    static bool available();  // false: app được dựng trên máy không có OpenCV

    // size: cạnh ô vuông quanh điểm chạm, tính theo bề rộng hình. Trả chuỗi rỗng nếu bám được, ngược lại là lý do.
    QString start(const QImage& frame, const QPointF& centre, double size);
    Result update(const QImage& frame);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
