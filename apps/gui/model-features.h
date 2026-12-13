// Đánh dấu phần mà KHY10S90 không có hoặc bỏ qua (nhiệt, laser, PiP, vài lệnh camera), để ẩn theo model đang chọn.
#pragma once

#include <QLayout>
#include <QVariant>
#include <QWidget>

constexpr const char* kFullModelOnly = "fullModelOnly";

inline void markFullModelOnly(QWidget* widget) {
    widget->setProperty(kFullModelOnly, true);
}

// Cả một hàng, kể cả nhãn tiêu đề. Gọi sau khi đã thêm đủ widget vào hàng.
inline void markFullModelOnly(const QLayout* row) {
    for (int i = 0; i < row->count(); ++i) {
        if (QWidget* widget = row->itemAt(i)->widget()) {
            markFullModelOnly(widget);
        }
    }
}
