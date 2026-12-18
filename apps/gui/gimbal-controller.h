// Cầu nối giữa GUI và topotek::Gimbal: giữ kết nối, chạy lệnh chờ trên luồng phụ và đổi callback
// của thư viện thành signal trên UI thread. Mọi hàm (trừ postMessage) chỉ gọi từ UI thread.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <functional>
#include <map>
#include <memory>
#include <thread>

#include "topotek/gimbal.h"

class GimbalController : public QObject {
    Q_OBJECT

public:
    using Action = std::function<bool(topotek::Gimbal&)>;  // lệnh ghi, trả về ngay
    using Job = std::function<QString(topotek::Gimbal&)>;  // lệnh chờ, không được đụng widget

    explicit GimbalController(QObject* parent = nullptr);
    ~GimbalController() override;

    // Chỉ mở socket hoặc cổng serial, không gửi gói nào.
    bool connectUdp(const QString& ip, quint16 port, quint16 localPort);
    bool connectSerial(const QString& device);
    QString linkName() const { return linkName_; }  // "UDP" hoặc "serial"
    void disconnectDevice();  // dừng mọi nút giữ, gửi stop, đợi luồng phụ rồi mới hủy
    bool isConnected() const { return gimbal_ != nullptr; }
    bool isRunning(const QString& name) const { return running_.contains(name); }
    bool isBusy() const { return !running_.isEmpty(); }  // còn lệnh chờ đang chạy

    // quiet: chỉ ghi thông báo khi lỗi, cho lệnh gửi liên tục theo chuột.
    bool send(const QString& name, const Action& action, bool quiet = false);
    // Từ chối nếu `name` đang chạy. quiet: chỉ phát jobFinished, cho lệnh hỏi định kỳ.
    bool runAsync(const QString& name, const Job& job, bool quiet = false);
    void stopAll();                                      // nút STOP

    std::uint64_t motionEpoch() { return gimbal_ ? gimbal_->motionEpoch() : 0; }
    std::uint64_t steerEpoch() { return gimbal_ ? gimbal_->steerEpoch() : 0; }
    topotek::Telemetry telemetry() const;
    topotek::Stats stats() const;
    void postMessage(const QString& text);  // gọi được từ mọi luồng

signals:
    void connectedChanged(bool connected);
    void releaseHoldsRequested();
    void message(const QString& text);
    void packetLogged(const QString& line);
    void jobFinished(const QString& name, const QString& result);
    void tick();  // 10 Hz khi đang kết nối, để vẽ lại telemetry

private:
    bool attach(std::unique_ptr<topotek::Transport> transport, char source, const std::string& error,
                const QString& opened);
    void finishJob(quint64 id, const QString& name, const QString& result, bool quiet);

    std::unique_ptr<topotek::Gimbal> gimbal_;
    std::map<quint64, std::thread> jobs_;
    QStringList running_;
    QString linkName_;
    quint64 nextJob_ = 0;
    QTimer timer_;
};
