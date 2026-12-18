// Một lần bám: từ lúc chạm vào vật tới khi người dùng chạm vật khác, bấm dừng hoặc ra lệnh quay khác. Nối bộ bám ảnh,
// góc gimbal, bộ ước lượng và luật điều khiển rồi gửi tốc độ quay. Chỉ sống trên UI thread.
#pragma once

#include <QCheckBox>
#include <QElapsedTimer>
#include <QTimer>
#include <memory>
#include <optional>

#include "panels/panel-base.h"
#include "track-control.h"
#include "track-engine.h"
#include "track-estimator.h"
#include "video-widget.h"

class TrackSession : public QObject {
public:
    struct Inputs {
        QDoubleSpinBox* size;  // % bề rộng hình
        QSpinBox* maxSpeed;
        QDoubleSpinBox* fov;
        QDoubleSpinBox* zoom;
        QSpinBox* delay;       // ms, từ lúc camera chụp tới lúc app nhận khung
        QDoubleSpinBox* lead;  // giây nhìn đón trước vật, 0 là giữ vật ở giữa
        const QCheckBox* feedForward;  // bù vận tốc của vật
        const QCheckBox* invertYaw;
        const QCheckBox* invertPitch;
        QLabel* state;
    };

    TrackSession(GimbalController* controller, VideoWidget* video, const Inputs& inputs, QObject* parent);
    void begin(const QPointF& point);
    void finish(const QString& reason, bool sendStop);

private:
    enum class Phase { Idle, Starting, Running };
    struct Reading {
        std::optional<topotek::Attitude> attitude;
        double time = 0;
    };

    double now() const { return clock_.nsecsElapsed() * 1e-9; }
    void say(const QString& text);
    void onBegan(const QString& problem);
    void onUpdated(const TargetTracker::Result& result, double arrived);
    void steer();
    TrackRates follow(double seconds);
    void readAngle();
    void onAngle();
    QPointF offsetOf(const QRectF& box) const;  // so với giữa hình người dùng thấy, đơn vị bề rộng hình
    bool stuckToScreen(const QPointF& offset);

    GimbalController* controller_;
    VideoWidget* video_;
    Inputs in_;
    TrackEngine engine_;
    TrackControl control_;
    AttitudeHistory history_;
    BearingFilter filter_;
    QTimer send_;
    QElapsedTimer clock_;
    double lastResult_ = 0;
    double lastSeen_ = -1;
    double lastSend_ = 0;
    double lastAngle_ = -1;  // lúc hỏi góc lần cuối
    double angleAt_ = 0;     // lúc nhận được góc lần cuối
    TargetTracker::Result last_;
    std::optional<topotek::Attitude> angle_;
    std::shared_ptr<Reading> reading_;
    TrackRates sent_;         // theo chiều hình, trước khi đảo
    double againstYaw_ = 0;   // độ gimbal đã quay ngược chiều lệnh
    double againstPitch_ = 0;
    QPointF stuckAt_;
    double turned_ = 0;  // độ, từ lần cuối khung nhúc nhích trên màn hình
    std::uint64_t epoch_ = 0;
    Phase phase_ = Phase::Idle;
};
