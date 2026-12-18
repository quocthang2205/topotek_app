// Mô phỏng đúng chuỗi TrackSession: hình trễ -> lịch sử góc -> lọc world bearing -> điều khiển tốc độ 10 Hz.
#include <algorithm>
#include <cmath>
#include <deque>
#include <iomanip>
#include <iostream>
#include <string>

#include "test_support.h"
#include "track-control.h"
#include "track-estimator.h"

namespace {
constexpr double kDt = 0.1;
struct Pose { double time, yaw, pitch; };
struct Scenario {
    const char* name;
    double targetRate = 0;
    double actualDelay = 0.3;
    double assumedDelay = 0.3;
    double fovFactor = 1;
    double occlusionFrom = 100;
    double occlusionUntil = 100;
    double startPitch = 0;
    bool feedForward = true;
    double assumedZoom = 1;
};
struct Result {
    double overshoot = 0, finalError = 0, meanTail = 0, peak = 0;
    double tailMin = 1e9, tailMax = -1e9;
    int tailReversals = 0;
};

Pose poseAt(const std::deque<Pose>& poses, double time) {
    if (time <= poses.front().time) return poses.front();
    for (std::size_t i = 1; i < poses.size(); ++i) {
        if (time <= poses[i].time) {
            const double f = (time - poses[i - 1].time) / (poses[i].time - poses[i - 1].time);
            return {time, poses[i - 1].yaw + f * (poses[i].yaw - poses[i - 1].yaw),
                    poses[i - 1].pitch + f * (poses[i].pitch - poses[i - 1].pitch)};
        }
    }
    return poses.back();
}

double angleBetween(const trackmath::Vec3& a, const trackmath::Vec3& b) {
    return std::acos(std::clamp(trackmath::dot(a, b), -1.0, 1.0)) * kDegPerRad;
}

Result run(const Scenario& s) {
    AttitudeHistory history;
    BearingFilter filter;
    TrackControl control;
    std::deque<Pose> poses{{-1, 0, s.startPitch}};
    double yaw = 0, pitch = s.startPitch;
    const double baseElevation = -s.startPitch / kDegPerRad;
    Result result;
    double tail = 0;
    int tailCount = 0;
    double previousTailError = 0;
    for (int step = 0; step <= 300; ++step) {
        const double now = step * kDt;
        poses.push_back({now, yaw, pitch});
        while (poses.size() > 2 && now - poses[1].time > 2) poses.pop_front();
        history.add(now, yaw, pitch);

        if (!(now >= s.occlusionFrom && now < s.occlusionUntil)) {
            const double actualTaken = now - s.actualDelay;
            const Pose takenPose = poseAt(poses, actualTaken);
            const auto targetThen = directionOf(0.18 + s.targetRate * actualTaken, baseElevation);
            const auto trueRay = trackmath::transpose(trackmath::cameraToWorld(takenPose.yaw, takenPose.pitch)) * targetThen;
            if (trueRay.z > 0.05) {
                const double trueScale = 2 * std::tan(kDefaultFovDeg / 2 / kDegPerRad);
                const double x = trueRay.x / trueRay.z / trueScale;
                const double y = trueRay.y / trueRay.z / trueScale;
                const auto measuredRay = trackmath::pixelRay(x, y, kDefaultFovDeg * s.fovFactor, s.assumedZoom);
                const double assumedTaken = now - s.assumedDelay;
                const Bearing seen = bearingOf(history.rotationAt(assumedTaken) * measuredRay);
                filter.update(assumedTaken, seen.azimuth, seen.elevation, 0.3 / kDegPerRad);
            }
        }

        TrackRates rates{};
        if (filter.valid() && now - filter.lastTime() <= s.assumedDelay + 1.7) {
            const Bearing target = filter.predict(now, s.assumedDelay + 0.2);
            const auto toCamera = trackmath::transpose(history.rotationAt(now));
            const auto error = trackmath::losError(toCamera * directionOf(target.azimuth, target.elevation));
            const auto omega = s.feedForward ? toCamera * bearingOmega(target) : trackmath::Vec3{};
            rates = control.update(error, omega, history.pitchAt(now), 1, kDt, 25);
        } else {
            control.reset();
        }
        yaw += rates.yaw * kDt;
        pitch += rates.pitch * kDt;

        const auto targetNow = directionOf(0.18 + s.targetRate * now, baseElevation);
        const auto cameraNow = trackmath::cameraToWorld(yaw, pitch) * trackmath::Vec3{0, 0, 1};
        const double error = angleBetween(cameraNow, targetNow);
        result.peak = std::max(result.peak, error);
        if (now > 8) result.overshoot = std::max(result.overshoot, std::max(0.0, -trackmath::losError(trackmath::transpose(trackmath::cameraToWorld(yaw, pitch)) * targetNow).y * kDegPerRad));
        if (now > 25) {
            const auto cameraError = trackmath::losError(trackmath::transpose(trackmath::cameraToWorld(yaw, pitch)) * targetNow);
            const double signedError = cameraError.y * kDegPerRad;
            if (tailCount > 0 && signedError * previousTailError < 0 && std::abs(signedError) > 0.05 &&
                std::abs(previousTailError) > 0.05) {
                ++result.tailReversals;
            }
            previousTailError = signedError;
            result.tailMin = std::min(result.tailMin, signedError);
            result.tailMax = std::max(result.tailMax, signedError);
            tail += error;
            ++tailCount;
        }
        result.finalError = error;
    }
    result.meanTail = tail / tailCount;
    std::cout << std::fixed << std::setprecision(3) << s.name << ": overshoot=" << result.overshoot
              << " deg, final=" << result.finalError << " deg, tail_mean=" << result.meanTail
              << " deg, tail_range=[" << result.tailMin << ", " << result.tailMax
              << "] deg, reversals=" << result.tailReversals << "\n";
    return result;
}
}

TEST_CASE(closedLoopScenariosDoNotDivergeOrLimitCycle) {
    const Scenario scenarios[] = {
        {"static"}, {"moving", 0.035}, {"delay_0.1", 0.02, 0.1}, {"delay_0.8", 0.02, 0.8},
        {"fov_x0.7", 0.02, 0.3, 0.3, 0.7}, {"fov_x1.5", 0.02, 0.3, 0.3, 1.5},
        {"occlusion_1.5s", 0.02, 0.3, 0.3, 1, 8, 9.5}, {"pitch_85", 0.006, 0.3, 0.3, 1, 100, 100, 85},
    };
    for (const auto& scenario : scenarios) {
        const Result result = run(scenario);
        CHECK(result.peak < 35);
        CHECK(result.finalError < 5);
        CHECK(result.meanTail < 5);
    }
}

TEST_CASE(velocityFeedForwardAddsACommandIndependentOfLeadAndPi) {
    TrackControl with;
    TrackControl without;
    TrackRates fed{}, unfed{};
    for (int i = 0; i < 200; ++i) {
        const trackmath::Vec3 moving{0, 6.0 / kDegPerRad, 0};
        fed = with.update({}, moving, 0, 1, kDt, 25, true, 0);
        unfed = without.update({}, moving, 0, 1, kDt, 25, false, 0);
    }
    // Tách riêng nhánh bù vận tốc: vật ở giữa nên PI và nhìn đón đều bằng không.
    CHECK(fed.yaw >= 2);
    CHECK_EQ(unfed.yaw, 0);
}

TEST_CASE(wrongFovOrZoomByTwoDoesNotSettleIntoAnOscillation) {
    const Scenario scenarios[] = {
        {"static_fov_x0.5", 0, 0.3, 0.3, 0.5},
        {"static_fov_x2", 0, 0.3, 0.3, 2},
        {"moving_fov_x0.5", 0.035, 0.3, 0.3, 0.5},
        {"moving_fov_x2", 0.035, 0.3, 0.3, 2},
        {"static_zoom_x0.5", 0, 0.3, 0.3, 1, 100, 100, 0, true, 0.5},
        {"static_zoom_x2", 0, 0.3, 0.3, 1, 100, 100, 0, true, 2},
        {"moving_zoom_x0.5", 0.035, 0.3, 0.3, 1, 100, 100, 0, true, 0.5},
        {"moving_zoom_x2", 0.035, 0.3, 0.3, 1, 100, 100, 0, true, 2},
        {"moving_fov_x0.5_delay_high", 0.035, 0.1, 0.8, 0.5},
        {"moving_fov_x2_delay_low", 0.035, 0.8, 0.1, 2},
        {"moving_zoom_x0.5_delay_high", 0.035, 0.1, 0.8, 1, 100, 100, 0, true, 0.5},
        {"moving_zoom_x2_delay_low", 0.035, 0.8, 0.1, 1, 100, 100, 0, true, 2},
    };
    for (const auto& scenario : scenarios) {
        const Result result = run(scenario);
        CHECK(result.peak < 35);
        CHECK(result.finalError < 8);
        CHECK(result.meanTail < 8);
        // Đổi dấu nhiều lần ở 5 giây cuối là dao động, dù sai số trung bình vẫn có vẻ nhỏ.
        CHECK_EQ(result.tailReversals, 0);
        CHECK(result.tailMax - result.tailMin < 12);
    }
}
