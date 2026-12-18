// Luật điều khiển: bù vận tốc của vật + PI theo sai số hướng nhìn có vùng chết, rồi làm mượt giới hạn gia tốc và độ
// giật. Ra tốc độ yaw/pitch °/s, đúng đơn vị của GSM. Không gửi gì.
#pragma once

#include "track-math.h"

struct TrackRates {
    int yaw = 0;
    int pitch = 0;
};

constexpr double kMaxAccel = 60;  // °/s²
constexpr double kMaxJerk = 600;  // °/s³

// Lọc bậc ba bám theo tốc độ đặt: |a| <= kMaxAccel, |jerk| <= kMaxJerk, |v| <= maxSpeed.
struct RateShaper {
    double speed = 0;
    double accel = 0;
    double step(double wanted, double seconds, double maxSpeed);
};

class TrackControl {
public:
    void reset();
    // error: vector trục-góc từ trục quang tới điểm cần nhìn (rad, hệ camera). targetOmega: vận tốc góc của vật
    // (rad/s, hệ camera). seconds: thời gian từ lần gọi trước.
    // feedForward: cộng thêm vận tốc của vật. leadSeconds: ngắm trước vật chừng này giây.
    TrackRates update(const trackmath::Vec3& error, const trackmath::Vec3& targetOmega, double pitchDeg, double zoom,
                      double seconds, int maxSpeed, bool feedForward = true, double leadSeconds = 0);

private:
    struct Axis {
        double drift = 0;   // phần tích phân
        double motion = 0;  // vận tốc của vật đã làm trơn, °/s
        RateShaper shaper;
        void smooth(double measured, double seconds);
        int step(double error, double feedForward, double seconds, int maxSpeed);
    };
    Axis yaw_;
    Axis pitch_;
    bool engaged_ = false;  // vùng chết có trễ: vào gần giữa thì nghỉ, lệch đủ xa mới làm tiếp
};
