#include "track-session.h"

#include <algorithm>
#include <cmath>

namespace {

using topotek::Gimbal;
using State = TargetTracker::State;

// Gửi lặp cả khi tốc độ không đổi, để một gói UDP rơi không làm gimbal giữ tốc độ cũ.
constexpr int kSendMs = 100;
constexpr double kBlink = 0.4;          // giây
constexpr double kAnglePeriod = 0.1;    // giây
constexpr int kAngleWaitMs = 1000;
constexpr double kAngleStale = 1.0;     // giây không đọc được góc: ước lượng không còn gắn với camera, phải đứng chờ
const char* const kAngleJob = "đọc góc để bám";
constexpr double kStale = 0.7;          // giây không có khung mới: quay tiếp là quay mù, phải đứng chờ
constexpr double kCoastAfter = 0.2;     // giây ngoài độ trễ hình: không có đo mới thì vận tốc bắt đầu tắt dần
constexpr double kCoastLimit = 1.5;     // giây trôi theo đà tối đa rồi đứng chờ
constexpr double kMeasureSigma = 0.3;   // độ ở 1x, nhiễu vị trí khung bám; chưa đo
// Gimbal quay ngược lệnh chừng này độ: chiều góc đọc về không khớp chiều lệnh tốc độ, bù trễ sẽ thành hồi tiếp dương.
constexpr double kMaxAgainst = 3;
// Gimbal đã quay chừng này mà khung vẫn nằm một chỗ xa giữa hình: khung đang dính vào thứ đứng yên trên màn hình
// (chữ OSD, vết bẩn trên kính, tay gimbal). Không dừng thì gimbal quay tới hết tầm.
constexpr double kStuckTurnDeg = 25;
constexpr double kStuckMove = 0.01;  // phần bề rộng hình
constexpr double kStuckOffset = 0.05;

}  // namespace

TrackSession::TrackSession(GimbalController* controller, VideoWidget* video, const Inputs& inputs, QObject* parent)
    : QObject(parent), controller_(controller), video_(video), in_(inputs), engine_(this) {
    clock_.start();
    send_.setInterval(kSendMs);
    connect(&send_, &QTimer::timeout, this, [this] { steer(); });
    connect(&engine_, &TrackEngine::began, this, [this](const QString& problem) { onBegan(problem); });
    connect(&engine_, &TrackEngine::updated, this,
            [this](const TargetTracker::Result& r, double arrived) { onUpdated(r, arrived); });
    connect(video->pipeline(), &VideoPipeline::frameReady, this,
            [this](const QImage& frame) { engine_.submit(frame, now()); });
    connect(video->pipeline(), &VideoPipeline::stopped, this, [this] { finish("đã tắt video", true); });
    connect(controller, &GimbalController::jobFinished, this, [this](const QString& job) {
        if (job == kAngleJob) {
            onAngle();
        }
    });
    // STOP và ngắt kết nối tự gửi lệnh dừng.
    connect(controller, &GimbalController::releaseHoldsRequested, this, [this] { finish("đã dừng", false); });
}

void TrackSession::say(const QString& text) {
    in_.state->setText("trạng thái: " + text);
}

void TrackSession::begin(const QPointF& point) {
    finish("đổi vật", true);
    if (!controller_->isConnected()) {
        say("chưa kết nối gimbal");
        return;
    }
    epoch_ = controller_->steerEpoch();
    phase_ = Phase::Starting;
    engine_.begin(video_->frame(), point, in_.size->value() / 100.0);
}

void TrackSession::finish(const QString& reason, bool sendStop) {
    if (phase_ == Phase::Idle) {
        return;
    }
    const bool moving = phase_ == Phase::Running;
    phase_ = Phase::Idle;
    send_.stop();
    engine_.cancel();
    video_->setTrackBox({}, false);
    say(reason);
    controller_->postMessage("bám mục tiêu: " + reason);  // bảng trạng thái bị ghi đè ở lần chạm sau, nhật ký thì còn
    if (moving && sendStop && controller_->isConnected()) {
        controller_->send("dừng bám", [](Gimbal& g) { return g.stop(); });
    }
}

void TrackSession::onBegan(const QString& problem) {
    if (!problem.isEmpty()) {
        finish("không bám: " + problem, false);
        return;
    }
    if (controller_->steerEpoch() != epoch_) {
        finish("đã hủy vì có lệnh khác chen vào", false);
        return;
    }
    phase_ = Phase::Running;
    last_ = {State::Hidden, {}, 0};  // chưa có khung nào được tính thì chưa quay
    control_.reset();
    history_.clear();
    filter_.reset();
    sent_ = {};
    againstYaw_ = againstPitch_ = 0;
    turned_ = 0;
    angle_.reset();
    reading_.reset();
    lastSeen_ = -1;
    lastAngle_ = -1;
    lastResult_ = lastSend_ = now();
    send_.start();
    say("đang bắt đầu");
}

QPointF TrackSession::offsetOf(const QRectF& box) const {
    const QSize frame = video_->frameSize();
    const double side = video_->isFlipped() ? -1.0 : 1.0;  // chiều quay tính theo hình người dùng thấy
    return {side * (box.center().x() - 0.5), side * (box.center().y() - 0.5) * frame.height() / frame.width()};
}

void TrackSession::onUpdated(const TargetTracker::Result& result, double arrived) {
    if (phase_ != Phase::Running) {
        return;
    }
    last_ = result;
    lastResult_ = now();
    if (result.state == State::Lost) {
        finish("bộ bám bị lỗi, chạm lại để bám", true);
        return;
    }
    if (result.state == State::Tracking && !history_.empty() && !video_->frame().isNull()) {
        lastSeen_ = now();
        // Hình này chụp trước đó một đoạn: ghép nó với góc camera đúng lúc chụp.
        const double taken = arrived - in_.delay->value() / 1000.0;
        const QPointF offset = offsetOf(result.box);
        const trackmath::Vec3 ray =
            trackmath::pixelRay(offset.x(), offset.y(), in_.fov->value(), in_.zoom->value());
        const Bearing seen = bearingOf(history_.rotationAt(taken) * ray);
        filter_.update(taken, seen.azimuth, seen.elevation, kMeasureSigma / kDegPerRad / in_.zoom->value());
    }
    // Mất một hai khung thì vẫn để khung xanh, kẻo nó nhấp nháy; mất thật mới đổi màu.
    video_->setTrackBox(result.box, lastSeen_ >= 0 && now() - lastSeen_ < kBlink);
}

TrackRates TrackSession::follow(double seconds) {
    const double time = now();
    const double delay = in_.delay->value() / 1000.0;
    const double coastAfter = delay + kCoastAfter;
    if (!filter_.valid() || time - filter_.lastTime() > coastAfter + kCoastLimit) {
        control_.reset();
        filter_.reset();
        say("không thấy vật, gimbal đứng chờ, thấy lại sẽ bám tiếp");
        return {};
    }
    const Bearing target = filter_.predict(time, coastAfter);
    const double zoom = in_.zoom->value();
    const trackmath::Vec3 aim = directionOf(target.azimuth, target.elevation);
    const trackmath::Mat3 toCamera = trackmath::transpose(history_.rotationAt(time));
    const trackmath::Vec3 error = trackmath::losError(toCamera * aim);
    const bool visible = last_.state == State::Tracking;
    say(QString(visible ? "ĐANG BÁM, lệch ngang %1°, dọc %2°" : "mất dấu, trôi theo đà, lệch ngang %1°, dọc %2°")
            .arg(error.y * kDegPerRad, 0, 'f', 1)
            .arg(-error.x * kDegPerRad, 0, 'f', 1));
    return control_.update(error, toCamera * bearingOmega(target), history_.pitchAt(time), zoom, seconds,
                           in_.maxSpeed->value(), in_.feedForward->isChecked(), in_.lead->value());
}

void TrackSession::steer() {
    if (controller_->steerEpoch() != epoch_) {
        // Lệnh mới hơn đang điều khiển gimbal, gửi dừng lúc này là phá lệnh đó.
        finish("đã nhường cho lệnh khác", false);
        return;
    }
    // Video lỗi thì khung hình bị xóa ngay: không còn kích thước để đổi ra góc.
    const bool frozen = now() - lastResult_ > kStale || video_->frame().isNull();
    const double seconds = now() - lastSend_;
    lastSend_ = now();
    readAngle();
    TrackRates rates;
    if (!angle_) {
        // Không biết camera đang nhìn đâu thì không biết quay chiều nào.
        say("đang đọc góc gimbal, chưa quay");
    } else if (now() - angleAt_ > kAngleStale) {
        control_.reset();
        filter_.reset();
        say("không đọc được góc gimbal, gimbal đứng chờ");
    } else if (frozen) {
        control_.reset();
        filter_.reset();
        video_->setTrackBox(last_.box, false);
        say("hình bị đứng, gimbal đứng chờ");
    } else {
        if (last_.state == State::Tracking && stuckToScreen(offsetOf(last_.box))) {
            finish("đã dừng: khung dính vào thứ đứng yên trên màn hình (chữ OSD, tay gimbal). Chạm vật khác", true);
            return;
        }
        rates = follow(seconds);
    }
    sent_ = rates;
    const int yaw = in_.invertYaw->isChecked() ? -rates.yaw : rates.yaw;
    const int pitch = in_.invertPitch->isChecked() ? -rates.pitch : rates.pitch;
    if (!controller_->send("bám mục tiêu", [=](Gimbal& g) { return g.rate(yaw, pitch); }, true)) {
        finish("gửi lệnh quay thất bại", true);
        return;
    }
    epoch_ = controller_->steerEpoch();
}

// Hỏi trên luồng phụ. Câu trả lời cho lần bám trước đến muộn thì bỏ: gimbal có thể đã ở góc khác hẳn.
void TrackSession::readAngle() {
    if ((lastAngle_ >= 0 && now() - lastAngle_ < kAnglePeriod) || controller_->isRunning(kAngleJob)) {
        return;
    }
    lastAngle_ = now();
    reading_ = std::make_shared<Reading>();
    const QElapsedTimer clock = clock_;  // bản chép để luồng phụ đọc giờ mà không đụng vào phiên
    controller_->runAsync(kAngleJob, [into = reading_, clock](Gimbal& g) {
        const double asked = clock.nsecsElapsed() * 1e-9;
        into->attitude = g.attitude(topotek::AngleMode::Gyro, topotek::Millis(kAngleWaitMs));
        into->time = (asked + clock.nsecsElapsed() * 1e-9) / 2;  // gimbal đo vào khoảng giữa lúc hỏi và lúc nhận
        return QString();
    }, true);
}

void TrackSession::onAngle() {
    if (phase_ != Phase::Running || !reading_ || !reading_->attitude) {
        return;
    }
    topotek::Attitude next = *reading_->attitude;
    const double time = reading_->time;
    reading_.reset();
    // Ô đảo nghĩa là trục đó của gimbal ngược chiều với hình, cả ở góc đọc về.
    next.yaw = in_.invertYaw->isChecked() ? -next.yaw : next.yaw;
    next.pitch = in_.invertPitch->isChecked() ? -next.pitch : next.pitch;
    if (angle_) {
        const double yaw = std::remainder(next.yaw - angle_->yaw, 360.0);
        const double pitch = next.pitch - angle_->pitch;
        turned_ += std::hypot(yaw, pitch);
        const auto against = [](double& total, int command, double moved) {
            if (std::abs(command) >= 2) {
                total = std::max(0.0, total - (command > 0 ? moved : -moved));
            }
        };
        against(againstYaw_, sent_.yaw, yaw);
        against(againstPitch_, sent_.pitch, pitch);
    }
    angle_ = next;
    angleAt_ = now();
    history_.add(time, next.yaw, next.pitch);
    if (std::max(againstYaw_, againstPitch_) > kMaxAgainst) {
        finish(QString("đã dừng: góc %1 đọc về ngược chiều lệnh quay, không bù trễ được trên máy này")
                   .arg(againstYaw_ > againstPitch_ ? "yaw" : "pitch"),
               true);
    }
}

bool TrackSession::stuckToScreen(const QPointF& offset) {
    if (std::hypot(offset.x(), offset.y()) < kStuckOffset ||
        std::hypot(offset.x() - stuckAt_.x(), offset.y() - stuckAt_.y()) > kStuckMove) {
        stuckAt_ = offset;
        turned_ = 0;
    }
    return turned_ > kStuckTurnDeg;
}
