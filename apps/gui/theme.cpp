#include "theme.h"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QStyleFactory>
#include <tuple>

namespace theme {

namespace {

constexpr int kIconSize = 64;

void drawGlyph(QPainter& p, Glyph glyph) {
    switch (glyph) {
    case Glyph::Gimbal:  // càng gimbal ôm đầu camera
        p.drawArc(QRectF(8, 6, 48, 48), 200 * 16, 140 * 16);
        p.drawRoundedRect(QRectF(19, 14, 26, 24), 6, 6);
        p.drawEllipse(QPointF(32, 26), 6, 6);
        p.drawLine(32, 54, 32, 60);
        break;
    case Glyph::View:  // khung hình trong khung hình
        p.drawRoundedRect(QRectF(6, 12, 52, 40), 5, 5);
        p.drawRoundedRect(QRectF(30, 30, 22, 16), 3, 3);
        break;
    case Glyph::Zoom:
        p.drawEllipse(QPointF(27, 27), 18, 18);
        p.drawLine(40, 40, 56, 56);
        p.drawLine(19, 27, 35, 27);
        p.drawLine(27, 19, 27, 35);
        break;
    case Glyph::Palette:
        p.drawEllipse(QRectF(7, 7, 50, 50));
        for (const QPointF& dot : {QPointF(22, 22), QPointF(42, 22), QPointF(20, 40)}) {
            p.drawEllipse(dot, 3, 3);
        }
        p.drawEllipse(QPointF(42, 41), 7, 7);
        break;
    case Glyph::Thermal:
        p.drawRoundedRect(QRectF(25, 6, 14, 38), 7, 7);
        p.drawEllipse(QPointF(32, 46), 11, 11);
        p.drawLine(32, 22, 32, 46);
        break;
    case Glyph::Pad:
        p.drawEllipse(QRectF(7, 7, 50, 50));
        p.drawEllipse(QPointF(32, 32), 9, 9);
        for (const QLineF& tick : {QLineF(32, 9, 32, 15), QLineF(32, 49, 32, 55), QLineF(9, 32, 15, 32),
                                   QLineF(49, 32, 55, 32)}) {
            p.drawLine(tick);
        }
        break;
    case Glyph::Focus:  // bốn góc khung ngắm quanh tâm
        for (const auto& [corner, sx, sy] : {std::tuple{QPointF(9, 9), 1, 1}, std::tuple{QPointF(55, 9), -1, 1},
                                             std::tuple{QPointF(9, 55), 1, -1}, std::tuple{QPointF(55, 55), -1, -1}}) {
            p.drawLine(corner, corner + QPointF(13 * sx, 0));
            p.drawLine(corner, corner + QPointF(0, 13 * sy));
        }
        p.drawEllipse(QPointF(32, 32), 8, 8);
        break;
    case Glyph::Camera:
        p.drawRoundedRect(QRectF(6, 18, 52, 36), 6, 6);
        p.drawLine(22, 18, 26, 10);
        p.drawLine(26, 10, 38, 10);
        p.drawLine(38, 10, 42, 18);
        p.drawEllipse(QPointF(32, 36), 10, 10);
        break;
    case Glyph::Snapshot:
        p.drawEllipse(QRectF(6, 6, 52, 52));
        p.setBrush(QColor(kText));
        p.drawEllipse(QRectF(17, 17, 30, 30));
        break;
    case Glyph::RecordOn:
        p.drawEllipse(QRectF(6, 6, 52, 52));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(kDanger));
        p.drawEllipse(QRectF(17, 17, 30, 30));
        break;
    case Glyph::RecordOff:
        p.drawEllipse(QRectF(6, 6, 52, 52));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(kDanger));
        p.drawRoundedRect(QRectF(21, 21, 22, 22), 3, 3);
        break;
    case Glyph::SdCard: {
        QPainterPath card;
        card.moveTo(14, 8);
        card.lineTo(40, 8);
        card.lineTo(52, 20);
        card.lineTo(52, 56);
        card.lineTo(14, 56);
        card.closeSubpath();
        p.drawPath(card);
        for (const int x : {22, 30, 38}) {
            p.drawLine(x, 14, x, 24);
        }
        break;
    }
    case Glyph::Sliders:
        for (const auto& [y, knob] : {std::pair{16, 42}, std::pair{32, 22}, std::pair{48, 36}}) {
            p.drawLine(8, y, 56, y);
            p.setBrush(QColor(kCard));
            p.drawEllipse(QPointF(knob, y), 5, 5);
        }
        break;
    case Glyph::Link:
        p.drawArc(QRectF(14, 22, 36, 36), 45 * 16, 90 * 16);
        p.drawArc(QRectF(4, 12, 56, 56), 45 * 16, 90 * 16);
        p.drawEllipse(QPointF(32, 46), 3, 3);
        break;
    }
}

}  // namespace

QIcon icon(Glyph glyph) {
    QPixmap pixmap(kIconSize, kIconSize);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(kText), 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    drawGlyph(painter, glyph);
    painter.end();
    return QIcon(pixmap);
}

void apply(QApplication& application) {
    application.setStyle(QStyleFactory::create("Fusion"));
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(kBackground));
    palette.setColor(QPalette::WindowText, QColor(kText));
    palette.setColor(QPalette::Base, QColor(kBackground));
    palette.setColor(QPalette::AlternateBase, QColor(kCard));
    palette.setColor(QPalette::Text, QColor(kText));
    palette.setColor(QPalette::Button, QColor(kCard));
    palette.setColor(QPalette::ButtonText, QColor(kText));
    palette.setColor(QPalette::Highlight, QColor(kAccent));
    palette.setColor(QPalette::HighlightedText, QColor(kText));
    palette.setColor(QPalette::ToolTipBase, QColor(kCard));
    palette.setColor(QPalette::ToolTipText, QColor(kText));
    palette.setColor(QPalette::PlaceholderText, QColor(kMuted));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(kMuted));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(kMuted));
    application.setPalette(palette);
    application.setStyleSheet(QString(R"(
        QFrame#card { background: %1; border-radius: 10px; }
        QFrame#divider { background: %2; border-radius: 2px; min-height: 4px; max-height: 4px; }
        QPushButton, QToolButton {
            background: %3; color: %4; border: 1px solid #6C84A2; border-radius: 9px;
            padding: 6px 10px; font-weight: bold;
        }
        QPushButton:hover, QToolButton:hover { background: #5B769A; }
        QPushButton:pressed, QPushButton:checked, QToolButton:pressed, QToolButton:checked { background: #000000; border-color: %5; }
        QPushButton:disabled, QToolButton:disabled { background: %2; color: %6; }
        QFrame#card QToolButton[bar="true"] { padding: 6px 1px; font-size: 12px; }
        QPushButton#stopAll {
            background: #C62828; border: 2px solid #FF8A80; font-size: 16px; padding: 8px 22px;
        }
        QPushButton#stopAll:pressed { background: #000000; }
        QTabBar::tab { background: %1; padding: 6px 10px; border-top-left-radius: 8px;
                       border-top-right-radius: 8px; }
        QTabBar::tab:selected { background: %3; }
        QPlainTextEdit { background: %1; border: none; border-radius: 10px; padding: 4px; }
    )").arg(kCard, kDivider, kButton, kText, kAccent, kMuted));
}

}  // namespace theme
