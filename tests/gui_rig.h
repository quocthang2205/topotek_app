// MainWindow thật trên platform offscreen, nối UDP loopback tới fake gimbal. Chỉ dùng 127.0.0.1.
#pragma once

#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTest>
#include <stdexcept>

#include "fake_gimbal.h"
#include "hold-button.h"
#include "main-window.h"
#include "topotek/packet.h"

namespace test {

inline QApplication& app() {
    qputenv("QT_QPA_PLATFORM", "offscreen");  // không bao giờ mở cửa sổ trên màn hình người dùng
    static int argc = 1;
    static char name[] = "gui-test";
    static char* argv[] = {name, nullptr};
    static QApplication application(argc, argv);
    return application;
}

template <typename Predicate>
bool pumpUntil(const Predicate& predicate, int limitMs = 3000) {
    QElapsedTimer timer;
    timer.start();
    while (!predicate()) {
        if (timer.elapsed() > limitMs) {
            return false;
        }
        QTest::qWait(5);
    }
    return true;
}

struct GuiRig {
    QApplication& application = app();
    topotek::fake::FakeGimbal fake;
    MainWindow window;

    explicit GuiRig(topotek::fake::Options options = {}) : fake(options) {
        std::string error;
        if (!fake.start(error)) {
            throw std::runtime_error(error);
        }
        window.findChild<QLineEdit*>("ip")->setText("127.0.0.1");
        window.findChild<QSpinBox*>("port")->setValue(fake.port());
        window.findChild<QSpinBox*>("localPort")->setValue(0);
        window.findChild<QComboBox*>("model")->setCurrentIndex(1);
        window.setAdvancedVisible(true);
        show();
    }

    void show() {
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window)) {
            throw std::runtime_error("window did not become active");
        }
    }

    void connectGimbal() {
        click(window.findChild<QPushButton*>("connect"));
        if (!window.controller()->isConnected()) {
            throw std::runtime_error("not connected");
        }
    }

    static void click(QPushButton* button) {
        if (!button) {
            throw std::runtime_error("button not found");
        }
        button->click();
    }

    // Nút theo chữ trong một tab; tab đó được mở để nút thật sự hiển thị.
    QPushButton* button(const QString& tab, const QString& text) {
        for (int i = 0; i < window.tabs()->count(); ++i) {
            if (window.tabs()->tabText(i) != tab) {
                continue;
            }
            window.tabs()->setCurrentIndex(i);
            for (QPushButton* candidate : window.tabs()->widget(i)->findChildren<QPushButton*>()) {
                if (candidate->text() == text) {
                    return candidate;
                }
            }
        }
        throw std::runtime_error(("no button " + tab + "/" + text).toStdString());
    }

    // Mở tab hoặc bảng phủ chứa widget để nó thật sự hiển thị.
    void reveal(QWidget* widget) {
        for (const auto& [name, toggle] : {std::pair{"zoomOverlay", "quickZoom"}, std::pair{"focusOverlay", "quickFocus"},
                                           std::pair{"gimbalOverlay", "quickGimbal"},
                                           std::pair{"padOverlay", "quickPad"}}) {
            QWidget* overlay = window.findChild<QWidget*>(name);
            if (overlay->isAncestorOf(widget) && !overlay->isVisible()) {
                window.findChild<QAbstractButton*>(toggle)->click();
            }
        }
        for (int i = 0; i < window.tabs()->count(); ++i) {
            if (window.tabs()->widget(i)->isAncestorOf(widget)) {
                window.tabs()->setCurrentIndex(i);
            }
        }
    }

    // Gói fake đã nhận, dạng "ID data" (data nhị phân giữ nguyên byte).
    std::vector<std::string> received() const {
        std::vector<std::string> out;
        for (const auto& bytes : fake.received()) {
            if (const auto frame = topotek::parseFrame(bytes)) {
                out.push_back(frame->id + " " + frame->data);
            }
        }
        return out;
    }

    // Số gói sau khi đường truyền đã lặng: lệnh dừng được gửi lặp, bản đến muộn không được tính
    // cho thao tác kế tiếp.
    std::size_t settledCount(int quietMs = 40) {
        std::size_t count = received().size();
        for (;;) {
            QTest::qWait(quietMs);
            const std::size_t now = received().size();
            if (now == count) {
                return count;
            }
            count = now;
        }
    }

    // Chờ một gói đúng "ID data" (hoặc bắt đầu bằng chuỗi đó) xuất hiện từ vị trí `from`.
    bool sawSince(std::size_t from, const std::string& prefix, int limitMs = 3000) {
        return pumpUntil([&] {
            const auto all = received();
            for (std::size_t i = from; i < all.size(); ++i) {
                if (all[i].rfind(prefix, 0) == 0) {
                    return true;
                }
            }
            return false;
        }, limitMs);
    }
};

}  // namespace test
