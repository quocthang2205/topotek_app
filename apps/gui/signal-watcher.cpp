#include "signal-watcher.h"

#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

#include <QCoreApplication>
#include <QSocketNotifier>

#include "main-window.h"

namespace {

int signalPipe[2] = {-1, -1};

// Trong handler chỉ được dùng hàm async-signal-safe: ghi một byte rồi để event loop xử lý.
void writeSignal(int number) {
    const char byte = static_cast<char>(number);
    const ssize_t ignored = ::write(signalPipe[1], &byte, 1);
    static_cast<void>(ignored);
}

}  // namespace

SignalWatcher::SignalWatcher(QObject* parent) : QObject(parent) {}

bool SignalWatcher::install() {
    if (signalPipe[0] < 0 && ::pipe2(signalPipe, O_CLOEXEC | O_NONBLOCK) != 0) {
        return false;
    }
    auto* notifier = new QSocketNotifier(signalPipe[0], QSocketNotifier::Read, this);
    connect(notifier, &QSocketNotifier::activated, this, [this] { readSignal(); });
    struct sigaction action {};
    action.sa_handler = writeSignal;
    action.sa_flags = SA_RESTART;
    sigemptyset(&action.sa_mask);
    bool installed = true;
    for (const int number : {SIGINT, SIGTERM, SIGHUP, SIGQUIT}) {
        installed = ::sigaction(number, &action, nullptr) == 0 && installed;
    }
    return installed;
}

void SignalWatcher::readSignal() {
    char byte = 0;
    if (::read(signalPipe[0], &byte, 1) == 1) {
        emit received(byte);
    }
}

bool installShutdownOnSignals(MainWindow& window) {
    auto* watcher = new SignalWatcher(&window);
    QObject::connect(watcher, &SignalWatcher::received, &window, [&window] {
        window.shutdown();  // gửi stop trước, rồi mới thoát (kể cả khi đang mở hộp xác nhận)
        QCoreApplication::quit();
    });
    return watcher->install();
}
