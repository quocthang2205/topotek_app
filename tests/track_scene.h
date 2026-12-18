// Cảnh giả có chi tiết để bám: nền và vật đều là hoa văn cố định, chỉ vị trí vật thay đổi.
#pragma once

#include <QImage>
#include <QPainter>
#include <QPointF>
#include <random>

namespace test {

inline QImage texture(int width, int height, unsigned seed, int cell) {
    QImage image(width, height, QImage::Format_RGB32);
    QPainter painter(&image);
    std::mt19937 random(seed);
    for (int y = 0; y < height; y += cell) {
        for (int x = 0; x < width; x += cell) {
            const int shade = static_cast<int>(random() % 200);
            painter.fillRect(x, y, cell, cell, QColor(shade, static_cast<int>(random() % 200), 255 - shade));
        }
    }
    return image;
}

// centre: 0..1 trên hình. Vật rộng 1/10 bề rộng hình.
inline QImage scene(const QPointF& centre, bool covered = false, const QSize& size = {1280, 720}) {
    static const QImage background = texture(1280, 720, 1, 40);
    static const QImage target = texture(128, 128, 2, 16);
    QImage image = background.scaled(size);
    QPainter painter(&image);
    const double side = size.width() / 10.0;
    const QPointF middle(centre.x() * size.width(), centre.y() * size.height());
    painter.drawImage(QRectF(middle - QPointF(side / 2, side / 2), QSizeF(side, side)), target);
    if (covered) {
        painter.fillRect(QRectF(middle - QPointF(side, side), QSizeF(2 * side, 2 * side)), Qt::darkGreen);
    }
    return image;
}

}  // namespace test
