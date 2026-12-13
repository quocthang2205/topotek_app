// Đánh dấu phần chỉ có trên máy có camera nhiệt / laser, để ẩn theo model đang chọn.
#pragma once

#include <QLayout>
#include <QVariant>
#include <QWidget>

constexpr const char* kThermalOnly = "thermalOnly";

inline void markThermalOnly(QWidget* widget) {
    widget->setProperty(kThermalOnly, true);
}

// Cả một hàng, kể cả nhãn tiêu đề. Gọi sau khi đã thêm đủ widget vào hàng.
inline void markThermalOnly(const QLayout* row) {
    for (int i = 0; i < row->count(); ++i) {
        if (QWidget* widget = row->itemAt(i)->widget()) {
            markThermalOnly(widget);
        }
    }
}
