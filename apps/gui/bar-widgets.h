// Mảnh ghép chung của hai thanh bên.
#pragma once

#include <QFrame>
#include <QPushButton>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariant>

#include "theme.h"

constexpr int kBarWidth = 96;

inline QFrame* makeBarFrame(QVBoxLayout*& layout) {
    auto* bar = new QFrame;
    bar->setObjectName("card");
    bar->setFixedWidth(kBarWidth);
    layout = new QVBoxLayout(bar);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);
    auto* divider = new QFrame;
    divider->setObjectName("divider");
    layout->addWidget(divider);
    return bar;
}

inline QToolButton* barButton(QVBoxLayout* layout, const QString& name, const QString& text, theme::Glyph glyph,
                              const QString& tip = {}) {
    auto* button = new QToolButton;
    button->setObjectName(name);
    button->setText(text);
    button->setToolTip(tip);
    button->setProperty("bar", true);
    button->setIcon(theme::icon(glyph));
    button->setIconSize(QSize(28, 28));
    button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    layout->addWidget(button);
    return button;
}

// Nút thật nằm trong tab đầy đủ. Nút nhanh bấm lại nút đó nên giữ nguyên hộp xác nhận và bước đọc lại.
inline QPushButton* tabButton(QTabWidget* tabs, const QString& tab, const QString& text) {
    for (int i = 0; i < tabs->count(); ++i) {
        if (tabs->tabText(i) != tab) {
            continue;
        }
        for (QPushButton* button : tabs->widget(i)->findChildren<QPushButton*>()) {
            if (button->text() == text) {
                return button;
            }
        }
    }
    return nullptr;
}

inline void forwardTo(QAbstractButton* quick, QPushButton* target) {
    if (!target) {
        quick->setEnabled(false);
        quick->setToolTip("không tìm thấy lệnh trong tab nâng cao");
        return;
    }
    if (quick->toolTip().isEmpty()) {
        quick->setToolTip(target->toolTip());
    }
    QObject::connect(quick, &QAbstractButton::clicked, target, &QPushButton::click);
}
