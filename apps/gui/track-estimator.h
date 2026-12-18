// Ước lượng hướng của vật trong hệ thế giới, để gimbal tự quay không bị tính thành vật chạy, và bù độ trễ hình.
// Thời gian tính bằng giây trên một đồng hồ đơn điệu. Không phụ thuộc Qt.
#pragma once

#include <deque>

#include "track-math.h"

// Góc gimbal đã đọc, theo thời gian: hình đến trễ nên phải biết camera nhìn đâu lúc chụp.
class AttitudeHistory {
public:
    void clear() { samples_.clear(); }
    bool empty() const { return samples_.empty(); }
    void add(double time, double yawDeg, double pitchDeg);
    // Nội suy giữa hai lần đọc; sau lần đọc cuối thì đi tiếp theo đà một đoạn ngắn.
    trackmath::Mat3 rotationAt(double time) const;
    double pitchAt(double time) const;

private:
    struct Sample {
        double time;
        double yaw;
        double pitch;
    };
    // Hai mẫu kẹp lấy `time` và vị trí của time giữa chúng (lớn hơn 1: ngoại suy).
    void around(double time, Sample& from, Sample& to, double& fraction) const;

    std::deque<Sample> samples_;
};

// Hướng của vật: azimuth quanh trục đứng (dương là sang trái), elevation (dương là lên), rad và rad/s.
struct Bearing {
    double azimuth = 0;
    double elevation = 0;
    double azimuthRate = 0;
    double elevationRate = 0;
};

Bearing bearingOf(const trackmath::Vec3& worldRay);
trackmath::Vec3 directionOf(double azimuth, double elevation);
// Vận tốc góc (hệ thế giới) của tia tới vật.
trackmath::Vec3 bearingOmega(const Bearing& bearing);

// Kalman vận tốc gần đều (có giảm chấn) cho từng góc, lọc bỏ lần đo nhảy bất thường.
class BearingFilter {
public:
    void reset() { valid_ = false; }
    bool valid() const { return valid_; }
    double lastTime() const { return time_; }  // thời điểm chụp của lần đo cuối được nhận
    // sigma: độ nhiễu của một lần đo (rad). false: lần đo bị loại.
    bool update(double time, double azimuth, double elevation, double sigma);
    // coastAfter: quá chừng này giây kể từ lần đo cuối thì coi như mất dấu, vận tốc tắt dần.
    Bearing predict(double time, double coastAfter) const;

private:
    struct Axis {
        double angle = 0;
        double rate = 0;
        double p00 = 0;
        double p01 = 0;
        double p11 = 0;
        void advance(double dt);
        void correct(double innovation, double variance);
    };
    void restart(double time, double azimuth, double elevation, double sigma);

    Axis azimuth_;
    Axis elevation_;
    double time_ = 0;
    int rejected_ = 0;
    bool valid_ = false;
};
