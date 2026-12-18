#include "track-estimator.h"

#include <algorithm>
#include <cmath>

using trackmath::Mat3;
using trackmath::Vec3;

namespace {

constexpr double kKeepSeconds = 4;       // dài hơn độ trễ hình lớn nhất cho phép nhập
constexpr double kMaxExtrapolate = 0.3;  // giây
// Các hằng số lọc dưới đây là giá trị khởi đầu, chưa hiệu chỉnh trên máy thật.
constexpr double kRateDamping = 0.2;     // 1/s: vận tốc vật tự giảm dần nếu không có đo mới
constexpr double kAccelNoise = 0.17;     // rad/s², khoảng 10°/s²
constexpr double kStartRateSigma = 0.2;  // rad/s
constexpr double kGate = 9.21;           // chi bình phương 99 %, 2 bậc tự do
constexpr int kMaxRejected = 3;          // đo lệch liên tiếp chừng này lần thì tin là vật đã đổi chỗ thật
constexpr double kMaxGap = 2.0;          // giây không có đo: vận tốc cũ không còn đáng tin
constexpr double kCoastDecay = 2.0;      // 1/s

double wrap(double angle) {
    return std::remainder(angle, 2.0 * 180.0 / kDegPerRad);
}

}  // namespace

void AttitudeHistory::add(double time, double yawDeg, double pitchDeg) {
    if (!samples_.empty() && time <= samples_.back().time) {
        return;
    }
    samples_.push_back({time, yawDeg, pitchDeg});
    while (samples_.size() > 2 && time - samples_.front().time > kKeepSeconds) {
        samples_.pop_front();
    }
}

void AttitudeHistory::around(double time, Sample& from, Sample& to, double& fraction) const {
    fraction = 0;
    if (samples_.empty()) {
        from = to = {time, 0, 0};
        return;
    }
    if (samples_.size() == 1 || time <= samples_.front().time) {
        from = to = samples_.front();
        return;
    }
    std::size_t i = 1;
    while (i + 1 < samples_.size() && samples_[i].time < time) {
        ++i;
    }
    from = samples_[i - 1];
    to = samples_[i];
    const double until = std::min(time, to.time + kMaxExtrapolate);
    fraction = (until - from.time) / (to.time - from.time);
}

Mat3 AttitudeHistory::rotationAt(double time) const {
    Sample from{};
    Sample to{};
    double fraction = 0;
    around(time, from, to, fraction);
    const Mat3 first = trackmath::cameraToWorld(from.yaw, from.pitch);
    const Mat3 second = trackmath::cameraToWorld(to.yaw, to.pitch);
    return first * trackmath::expSO3(fraction * trackmath::logSO3(trackmath::transpose(first) * second));
}

double AttitudeHistory::pitchAt(double time) const {
    Sample from{};
    Sample to{};
    double fraction = 0;
    around(time, from, to, fraction);
    return from.pitch + fraction * (to.pitch - from.pitch);
}

Bearing bearingOf(const Vec3& ray) {
    return {std::atan2(ray.y, ray.x), std::asin(std::clamp(ray.z / trackmath::norm(ray), -1.0, 1.0)), 0, 0};
}

Vec3 directionOf(double azimuth, double elevation) {
    return {std::cos(elevation) * std::cos(azimuth), std::cos(elevation) * std::sin(azimuth), std::sin(elevation)};
}

Vec3 bearingOmega(const Bearing& b) {
    const double ca = std::cos(b.azimuth);
    const double sa = std::sin(b.azimuth);
    const double ce = std::cos(b.elevation);
    const double se = std::sin(b.elevation);
    const Vec3 rate{-se * ca * b.elevationRate - ce * sa * b.azimuthRate,
                    -se * sa * b.elevationRate + ce * ca * b.azimuthRate, ce * b.elevationRate};
    return trackmath::cross(directionOf(b.azimuth, b.elevation), rate);
}

void BearingFilter::Axis::advance(double dt) {
    const double keep = std::exp(-kRateDamping * dt);
    const double q = kAccelNoise * kAccelNoise;
    angle += rate * dt;
    rate *= keep;
    const double n00 = p00 + 2 * dt * p01 + dt * dt * p11 + q * dt * dt * dt / 3;
    const double n01 = keep * (p01 + dt * p11) + q * dt * dt / 2;
    const double n11 = keep * keep * p11 + q * dt;
    p00 = n00;
    p01 = n01;
    p11 = n11;
}

void BearingFilter::Axis::correct(double innovation, double variance) {
    const double s = p00 + variance;
    const double k0 = p00 / s;
    const double k1 = p01 / s;
    angle += k0 * innovation;
    rate += k1 * innovation;
    p11 -= k1 * p01;
    p01 -= k0 * p01;
    p00 -= k0 * p00;
}

void BearingFilter::restart(double time, double azimuth, double elevation, double sigma) {
    azimuth_ = {azimuth, 0, sigma * sigma, 0, kStartRateSigma * kStartRateSigma};
    elevation_ = {elevation, 0, sigma * sigma, 0, kStartRateSigma * kStartRateSigma};
    time_ = time;
    rejected_ = 0;
    valid_ = true;
}

bool BearingFilter::update(double time, double azimuth, double elevation, double sigma) {
    // Càng nhìn gần thẳng đứng, cùng một sai số trên hình càng thành sai số azimuth lớn.
    const double spread = sigma / std::max(0.1, std::cos(elevation));
    if (!valid_ || time - time_ > kMaxGap) {
        restart(time, azimuth, elevation, spread);
        return true;
    }
    if (time <= time_) {
        return false;
    }
    Axis a = azimuth_;
    Axis e = elevation_;
    a.advance(time - time_);
    e.advance(time - time_);
    const double da = wrap(azimuth - a.angle);
    const double de = elevation - e.angle;
    if (da * da / (a.p00 + spread * spread) + de * de / (e.p00 + sigma * sigma) > kGate) {
        if (++rejected_ < kMaxRejected) {
            return false;
        }
        restart(time, azimuth, elevation, spread);
        return true;
    }
    a.correct(da, spread * spread);
    e.correct(de, sigma * sigma);
    azimuth_ = a;
    elevation_ = e;
    time_ = time;
    rejected_ = 0;
    return true;
}

Bearing BearingFilter::predict(double time, double coastAfter) const {
    const double ahead = std::max(0.0, time - time_);
    const double steady = std::min(ahead, coastAfter);
    const double coast = ahead - steady;
    const double fade = std::exp(-kCoastDecay * coast);
    const double travel = steady + (1.0 - fade) / kCoastDecay;
    return {azimuth_.angle + azimuth_.rate * travel,
            std::clamp(elevation_.angle + elevation_.rate * travel, -90.0 / kDegPerRad, 90.0 / kDegPerRad),
            azimuth_.rate * fade, elevation_.rate * fade};
}
