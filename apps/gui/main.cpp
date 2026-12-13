// topotek-gui: điều khiển gimbal Topotek. Không kết nối hay gửi gì cho tới khi người dùng bấm, trừ khi họ đã bật
// "Tự kết nối".
#include <QApplication>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <csignal>
#include <iostream>

#include "main-window.h"
#include "signal-watcher.h"
#include "theme.h"

namespace {

// Nhớ nút bật/tắt giữa các lần mở. Chỉ làm ở đây nên test không đọc cài đặt của người dùng.
void remember(QSettings& settings, QAbstractButton* button) {
    button->setChecked(settings.value(button->objectName(), false).toBool());
    QObject::connect(button, &QAbstractButton::toggled, button,
                     [&settings, button](bool on) { settings.setValue(button->objectName(), on); });
}

}  // namespace

int main(int argc, char** argv) {
    std::signal(SIGPIPE, SIG_IGN);  // SIGPIPE mặc định giết tiến trình mà không dừng gimbal
    QApplication application(argc, argv);
    theme::apply(application);
    MainWindow window;
    if (!installShutdownOnSignals(window)) {
        std::cerr << "warning: cannot catch termination signals; Ctrl+C will not send stop\n";
    }
    QObject::connect(&application, &QCoreApplication::aboutToQuit, &window, &MainWindow::shutdown);
    window.show();
    QSettings settings("topotek", "topotek-gui");
    remember(settings, window.findChild<QPushButton*>("flipVideo"));
    remember(settings, window.findChild<QToolButton*>("autoConnect"));  // bật sau cùng: nó mở video
    return application.exec();
}
