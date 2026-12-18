// Ghi luồng video nhận từ gimbal ra file .mkv trên máy tính, không giải mã và nén lại: hình và chữ OSD mà
// camera đã vẽ vào luồng được giữ nguyên. Chạy pipeline riêng để lỗi ổ đĩa không làm mất hình đang xem.
#pragma once

#include <QString>
#include <mutex>

typedef struct _GstCaps GstCaps;
typedef struct _GstElement GstElement;
typedef struct _GstSample GstSample;

class StreamRecorder {
public:
    StreamRecorder() = default;
    ~StreamRecorder();
    StreamRecorder(const StreamRecorder&) = delete;
    StreamRecorder& operator=(const StreamRecorder&) = delete;

    void submit(GstSample* sample);  // gói RTP, gọi từ luồng của GStreamer
    bool hasStream();                // đã nhận gói nào từ khi mở video chưa
    void forgetStream();             // video đã đóng: lần mở sau có thể đổi codec

    // Cả hai chỉ gọi từ UI thread. Trả chuỗi rỗng nếu ổn, ngược lại là lý do.
    QString start(const QString& path);
    QString stop();       // đóng file cho đúng, chờ tối đa vài giây
    QString takeError();  // lỗi phát sinh trong lúc ghi (đầy ổ đĩa...), rỗng nếu không có
    bool isRecording() const { return pipeline_ != nullptr; }

private:
    std::mutex mutex_;  // caps_ và input_
    GstCaps* caps_ = nullptr;
    GstElement* input_ = nullptr;
    GstElement* pipeline_ = nullptr;  // chỉ UI thread
};
