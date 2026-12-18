#include "gimbal-controller.h"

#include <QDateTime>
#include <QMetaObject>

#include "topotek/serial_transport.h"
#include "topotek/udp_transport.h"

namespace {

constexpr int kTickMs = 100;

QString packetLine(const topotek::RawPacket& packet) {
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
                            packet.at.time_since_epoch()).count();
    // Dựng thẳng theo UTC: đi qua giờ địa phương trên luồng IO là thừa và đụng tới TZ của libc.
    QString line = QDateTime::fromMSecsSinceEpoch(millis, Qt::UTC).toString("yyyy-MM-dd'T'HH:mm:ss.zzz'Z'");
    line += packet.outgoing ? " -> " : " <- ";
    // Gói GPS/UAV mang byte nhị phân nên in dạng \xNN.
    for (const char c : packet.bytes) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte >= 0x20 && byte <= 0x7E) {
            line += QLatin1Char(c);
        } else {
            line += QString("\\x%1").arg(byte, 2, 16, QLatin1Char('0'));
        }
    }
    return line;
}

}  // namespace

GimbalController::GimbalController(QObject* parent) : QObject(parent) {
    timer_.setInterval(kTickMs);
    connect(&timer_, &QTimer::timeout, this, &GimbalController::tick);
}

GimbalController::~GimbalController() {
    disconnectDevice();
}

bool GimbalController::connectUdp(const QString& ip, quint16 port, quint16 localPort) {
    disconnectDevice();
    std::string error;
    auto transport = topotek::UdpTransport::open({ip.toStdString(), port, localPort}, error);
    linkName_ = "UDP";
    return attach(std::move(transport), 'P', error,
                  QString("đã mở UDP tới %1:%2, chưa gửi gói nào").arg(ip).arg(port));
}

bool GimbalController::connectSerial(const QString& device) {
    disconnectDevice();
    if (device.isEmpty()) {
        emit message("không kết nối được: chưa nhập cổng serial");
        return false;
    }
    std::string error;
    auto transport = topotek::SerialTransport::open(device.toStdString(), error);
    linkName_ = "serial";
    return attach(std::move(transport), 'U', error,
                  QString("đã mở %1 (115200 8N1), chưa gửi gói nào").arg(device));
}

bool GimbalController::attach(std::unique_ptr<topotek::Transport> transport, char source,
                              const std::string& error, const QString& opened) {
    if (!transport) {
        emit message("không kết nối được: " + QString::fromStdString(error));
        return false;
    }
    try {
        topotek::GimbalOptions options;
        options.source = source;
        gimbal_ = std::make_unique<topotek::Gimbal>(std::move(transport), options);
    } catch (const std::exception& failure) {
        emit message(QString("không tạo được Gimbal: ") + failure.what());
        return false;
    }
    // Hai callback chạy trên luồng ghi log và luồng IO: chỉ xếp hàng sang UI thread.
    gimbal_->setPacketLogger([this](const topotek::RawPacket& packet) {
        const QString line = packetLine(packet);
        QMetaObject::invokeMethod(this, [this, line] { emit packetLogged(line); }, Qt::QueuedConnection);
    });
    gimbal_->setFrameHandler([this](const topotek::Frame& frame) {
        if (frame.id == "ERE") {
            postMessage("gimbal trả ERE (từ chối lệnh)");
        }
    });
    timer_.start();
    emit connectedChanged(true);
    emit message(opened);
    return true;
}

void GimbalController::disconnectDevice() {
    if (!gimbal_) {
        return;
    }
    emit releaseHoldsRequested();  // khi gimbal_ còn sống để lệnh dừng của từng nút đi được
    gimbal_->stop();
    gimbal_->abortWaits();
    for (auto& job : jobs_) {
        job.second.join();
    }
    jobs_.clear();
    running_.clear();
    timer_.stop();
    gimbal_.reset();  // destructor dừng tiếp laser liên tục, luồng góc...
    emit connectedChanged(false);
    emit message("đã ngắt kết nối (đã gửi stop)");
}

bool GimbalController::send(const QString& name, const Action& action, bool quiet) {
    if (!gimbal_) {
        emit message(name + ": chưa kết nối");
        return false;
    }
    try {
        const bool sent = action(*gimbal_);
        if (!sent || !quiet) {
            emit message(name + (sent ? ": đã gửi (gimbal chưa xác nhận)" : ": gửi thất bại"));
        }
        return sent;
    } catch (const std::exception& failure) {
        emit message(name + ": " + failure.what());
        return false;
    }
}

bool GimbalController::runAsync(const QString& name, const Job& job, bool quiet) {
    if (!gimbal_) {
        emit message(name + ": chưa kết nối");
        return false;
    }
    if (running_.contains(name)) {
        emit message(name + ": lệnh trước còn đang chạy");
        return false;
    }
    const quint64 id = ++nextJob_;
    topotek::Gimbal* gimbal = gimbal_.get();  // chỉ bị hủy sau khi mọi luồng đã join
    try {
        jobs_[id] = std::thread([this, gimbal, id, name, job, quiet] {
            QString result;
            try {
                result = job(*gimbal);
            } catch (const std::exception& failure) {
                result = failure.what();
            }
            QMetaObject::invokeMethod(
                this, [this, id, name, result, quiet] { finishJob(id, name, result, quiet); }, Qt::QueuedConnection);
        });
    } catch (const std::exception& failure) {
        jobs_.erase(id);
        emit message(name + ": " + failure.what());
        return false;
    }
    running_ << name;
    return true;
}

void GimbalController::finishJob(quint64 id, const QString& name, const QString& result, bool quiet) {
    const auto job = jobs_.find(id);
    if (job == jobs_.end()) {
        return;  // đã ngắt kết nối: kết quả cũ không còn ý nghĩa
    }
    job->second.join();
    jobs_.erase(job);
    running_.removeOne(name);
    if (!quiet) {
        emit message(name + ": " + result);
    }
    emit jobFinished(name, result);
}

void GimbalController::stopAll() {
    emit releaseHoldsRequested();
    send("stop", [](topotek::Gimbal& gimbal) { return gimbal.stop(); });
    // Người bấm STOP mong mọi thứ đang hoạt động đều tắt, kể cả laser liên tục.
    send("lrf stop", [](topotek::Gimbal& gimbal) {
        return gimbal.lrf(topotek::LrfMode::Stop, topotek::Millis(0)).sent;
    });
    // Nút giữ đã nhả thì không gửi dừng lần nữa, mà gói dừng lúc nhả có thể đã rơi.
    send("stop lens", [](topotek::Gimbal& gimbal) { return gimbal.stopLens(); });
}

topotek::Telemetry GimbalController::telemetry() const {
    return gimbal_ ? gimbal_->telemetry() : topotek::Telemetry{};
}

topotek::Stats GimbalController::stats() const {
    return gimbal_ ? gimbal_->stats() : topotek::Stats{};
}

void GimbalController::postMessage(const QString& text) {
    QMetaObject::invokeMethod(this, [this, text] { emit message(text); }, Qt::QueuedConnection);
}
