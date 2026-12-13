// SIGINT/SIGTERM/SIGHUP/SIGQUIT không chạy destructor: đổi chúng thành signal Qt để còn gửi stop.
#pragma once

#include <QObject>

class MainWindow;

// Gọi một lần cho mỗi tiến trình. false: không cài được, tín hiệu giữ hành vi mặc định.
bool installShutdownOnSignals(MainWindow& window);

class SignalWatcher : public QObject {
    Q_OBJECT

public:
    explicit SignalWatcher(QObject* parent = nullptr);
    bool install();

signals:
    void received(int number);

private:
    void readSignal();
};
