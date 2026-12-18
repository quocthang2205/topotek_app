#include "track-control.h"

#include <algorithm>
#include <cmath>

namespace {

// Độ trễ còn lại sau khi bù chưa đo được, nên giữ hệ số thấp đã chạy trên máy thật.
constexpr double kGain = 0.8;       // °/s cho mỗi độ lệch
constexpr double kDriftGain = 0.1;  // °/s thêm mỗi giây cho mỗi độ lệch
// Ước lượng vận tốc lẫn một phần chuyển động của chính gimbal khi độ trễ hoặc zoom nhập sai; bù thẳng thì thành hồi
// tiếp dương và gimbal lắc. Làm trơn chậm và chỉ bù một nửa để phần tích phân lo nốt.
constexpr double kFeedForward = 0.5;
constexpr double kMotionTau = 3.0;  // giây
constexpr double kMaxLead = 8;      // độ ở 1x, để vật không bị đẩy ra sát mép
// Vùng chết theo góc lệch (độ, ở 1x; zoom càng lớn vùng càng hẹp). Giá trị khởi đầu, chưa hiệu chỉnh.
constexpr double kInner = 0.2;
constexpr double kRelease = 0.4;
constexpr double kEngage = 0.8;
constexpr double kOuter = 1.2;
// Băng thông hai tầng của bộ làm mượt (1/s); tầng trong nhanh hơn ít nhất hai lần thì không vọt đáng kể.
constexpr double kAccelBandwidth = 4;
constexpr double kJerkBandwidth = 10;
constexpr double kShaperStep = 0.01;  // giây

double smoothstep(double value, double from, double to) {
    const double t = std::clamp((value - from) / (to - from), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

}  // namespace

double RateShaper::step(double wanted, double seconds, double maxSpeed) {
    wanted = std::clamp(wanted, -maxSpeed, maxSpeed);
    // Vòng gọi bị khựng lâu thì không tích một bước khổng lồ.
    for (double left = std::min(seconds, 0.5); left > 1e-9; left -= kShaperStep) {
        const double dt = std::min(left, kShaperStep);
        const double accelWanted = std::clamp(kAccelBandwidth * (wanted - speed), -kMaxAccel, kMaxAccel);
        const double jerk = std::clamp(kJerkBandwidth * (accelWanted - accel), -kMaxJerk, kMaxJerk);
        accel = std::clamp(accel + jerk * dt, -kMaxAccel, kMaxAccel);
        speed = std::clamp(speed + accel * dt, -maxSpeed, maxSpeed);
    }
    return speed;
}

void TrackControl::reset() {
    yaw_ = {};
    pitch_ = {};
    engaged_ = false;
}

void TrackControl::Axis::smooth(double measured, double seconds) {
    motion += (measured - motion) * (1.0 - std::exp(-seconds / kMotionTau));
}

int TrackControl::Axis::step(double error, double feedForward, double seconds, int maxSpeed) {
    const double limit = maxSpeed;
    const double wanted = feedForward + kGain * error + drift;
    // Đã chạm trần mà còn cộng thêm thì lúc vật dừng gimbal sẽ lao quá.
    if (std::abs(wanted) < limit || wanted * error < 0) {
        drift = std::clamp(drift + kDriftGain * error * seconds, -limit, limit);
    }
    const double shaped = shaper.step(feedForward + kGain * error + drift, seconds, limit);
    return static_cast<int>(std::lround(shaped));
}

TrackRates TrackControl::update(const trackmath::Vec3& error, const trackmath::Vec3& targetOmega, double pitchDeg,
                                double zoom, double seconds, int maxSpeed, bool feedForward, double leadSeconds) {
    const double angle = trackmath::norm(error) * kDegPerRad * zoom;
    engaged_ = engaged_ ? angle >= kRelease : angle > kEngage;
    const double weight = engaged_ ? smoothstep(angle, kInner, kOuter) : 0.0;
    const trackmath::JointRates off = trackmath::jointRates(weight * kDegPerRad * error, pitchDeg);
    const trackmath::JointRates moving = trackmath::jointRates(kDegPerRad * targetOmega, pitchDeg);
    yaw_.smooth(moving.yaw, seconds);
    pitch_.smooth(moving.pitch, seconds);
    const auto run = [&](Axis& axis, double offset) {
        const double limit = kMaxLead / zoom;
        const double lead = std::clamp(leadSeconds * axis.motion, -limit, limit);
        return axis.step(offset + lead, feedForward ? kFeedForward * axis.motion : 0.0, seconds, maxSpeed);
    };
    return {run(yaw_, off.yaw), run(pitch_, off.pitch)};
}
