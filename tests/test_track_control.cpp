// Luật điều khiển phải đúng dấu, có vùng chết có trễ, và luôn giữ các giới hạn động học.
#include <cmath>
#include "camera-view.h"
#include "test_support.h"
#include "track-control.h"

namespace {
constexpr double kDt = 0.01;
trackmath::Vec3 errorDeg(double yaw, double pitch = 0) { return {-pitch / kDegPerRad, yaw / kDegPerRad, 0}; }
}

TEST_CASE(rateShaperRespectsSpeedAccelerationAndJerkLimits) {
    RateShaper shaper;
    double previousSpeed = 0, previousAccel = 0;
    for (int i = 0; i < 2000; ++i) {
        const double wanted = i < 700 ? 100 : (i < 1400 ? -100 : 0);
        const double speed = shaper.step(wanted, kDt, 17);
        const double accel = (speed - previousSpeed) / kDt;
        const double jerk = (accel - previousAccel) / kDt;
        CHECK(std::abs(speed) <= 17 + 1e-9);
        CHECK(std::abs(accel) <= kMaxAccel + 1e-8);
        CHECK(std::abs(jerk) <= kMaxJerk + 1e-6);
        previousSpeed = speed;
        previousAccel = accel;
    }
}

TEST_CASE(controllerSignsLimitAndReset) {
    TrackControl control;
    CHECK(control.update({}, {}, 0, 1, 0.1, 20).yaw == 0);
    TrackRates rates{};
    for (int i = 0; i < 100; ++i) rates = control.update(errorDeg(20, -20), {}, 0, 1, 0.1, 7);
    CHECK(rates.yaw > 0 && rates.pitch < 0);
    CHECK(std::abs(rates.yaw) <= 7 && std::abs(rates.pitch) <= 7);
    control.reset();
    CHECK(control.update({}, {}, 0, 1, 0.1, 20).yaw == 0);
}

TEST_CASE(deadbandAndHysteresisDoNotChatter) {
    TrackControl control;
    for (int i = 0; i < 20; ++i) CHECK(control.update(errorDeg(0.7), {}, 0, 1, 0.1, 20).yaw == 0);
    for (int i = 0; i < 20; ++i) control.update(errorDeg(1.0), {}, 0, 1, 0.1, 20);
    CHECK(control.update(errorDeg(0.6), {}, 0, 1, 0.1, 20).yaw > 0);
    for (int i = 0; i < 100; ++i) control.update(errorDeg(0.3), {}, 0, 1, 0.1, 20);
    CHECK(control.update(errorDeg(0.3), {}, 0, 1, 0.1, 20).yaw == 0);
}

TEST_CASE(velocityFeedForwardUsesJointSignConvention) {
    TrackControl control;
    TrackRates rates{};
    for (int i = 0; i < 100; ++i) rates = control.update({}, {0, 5.0 / kDegPerRad, 0}, 0, 1, 0.1, 20);
    CHECK(rates.yaw > 0);
}

TEST_CASE(viewAngleReachesHalfTheFieldOfViewAtTheEdge) {
    CHECK(std::abs(viewAngle(0.5, 61.5, 1) - 30.75) < 0.01);
    CHECK(std::abs(viewAngle(-0.5, 61.5, 1) + 30.75) < 0.01);
    CHECK(viewAngle(0.5, 61.5, 10) < 4);
}

namespace {
struct Look { double yaw = 0; double pitch = 0; };
bool project(const Look& target, const Look& at, double& x, double& y) {
    const double pitch = target.pitch / kDegPerRad, yaw = (target.yaw - at.yaw) / kDegPerRad;
    const double tilt = at.pitch / kDegPerRad;
    const double ahead = std::cos(pitch) * std::cos(yaw), right = std::cos(pitch) * std::sin(yaw);
    const double below = std::sin(pitch), depth = ahead * std::cos(tilt) + below * std::sin(tilt);
    const double scale = 2 * std::tan(kDefaultFovDeg / 2 / kDegPerRad);
    x = right / depth / scale;
    y = (below * std::cos(tilt) - ahead * std::sin(tilt)) / depth / scale;
    return depth > 0.01;
}
}

TEST_CASE(oneTurnPutsThePointInTheMiddleAtAnyPitch) {
    for (const double pitch : {-30.0, 0.0, 45.0, 80.0, 90.0, 100.0, 120.0}) {
        for (const double x : {-0.4, 0.0, 0.3}) for (const double y : {-0.25, 0.0, 0.2}) {
            const Turn turn = turnTo(x, y, kDefaultFovDeg, 1, pitch);
            double seenX = 0, seenY = 0;
            CHECK(project({turn.yaw, pitch + turn.pitch}, {0, pitch}, seenX, seenY));
            CHECK(std::abs(seenX - x) < 1e-6 && std::abs(seenY - y) < 1e-6);
        }
    }
    CHECK(turnTo(0.2, 0, kDefaultFovDeg, 1, 0).yaw > 0);
    CHECK(turnTo(0.2, 0, kDefaultFovDeg, 1, 120).yaw < 0);
}
