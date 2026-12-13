// topotek-gui: điều khiển gimbal Topotek. Không kết nối hay gửi gì cho tới khi người dùng bấm.
#include <QApplication>
#include <csignal>
#include <iostream>

#include "main-window.h"
#include "signal-watcher.h"
#include "theme.h"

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
    return application.exec();
}
