// Sửa địa chỉ của yêu cầu SETUP mà rtspsrc dựng sai với camera Topotek.
#pragma once

#include <QByteArray>

typedef struct _GstElement GstElement;

// Camera trả Content-Base không có "/" ở cuối, nên rtspsrc thay mất đoạn cuối "stream=N" bằng tên
// track: ".../realvideo" thay vì ".../stream=N/realvideo", và camera đóng kết nối.
// Chỉ sửa đúng trường hợp đó; địa chỉ khác được trả lại nguyên vẹn.
QByteArray correctedSetupUrl(const QByteArray& location, const QByteArray& requestUrl);

// Không làm gì nếu source không phải rtspsrc.
void installRtspSetupFix(GstElement* source, const QByteArray& location);
