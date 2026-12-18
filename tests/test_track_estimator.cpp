// Bộ lọc phải tách chuyển động gimbal khỏi chuyển động vật, loại ngoại lai và coast an toàn.
#include <cmath>
#include "test_support.h"
#include "track-estimator.h"

TEST_CASE(staticWorldBearingDoesNotMoveWhenGimbalRotates) {
    AttitudeHistory history;
    const auto target = directionOf(0.4, -0.2);
    BearingFilter filter;
    for (int i = 0; i <= 50; ++i) {
        const double t = i * 0.1;
        history.add(t, i * 1.2, 10 * std::sin(t));
        const auto ray = trackmath::transpose(history.rotationAt(t)) * target;
        const Bearing seen = bearingOf(history.rotationAt(t) * ray);
        CHECK(filter.update(t, seen.azimuth, seen.elevation, 0.002));
    }
    const Bearing result = filter.predict(5, 0.2);
    CHECK(std::abs(result.azimuth - 0.4) < 1e-9);
    CHECK(std::abs(result.elevation + 0.2) < 1e-9);
    CHECK(std::abs(result.azimuthRate) < 1e-8);
}

TEST_CASE(constantVelocityPredictionCompensatesDelay) {
    BearingFilter filter;
    constexpr double rate = 0.08;
    for (int i = 0; i <= 80; ++i) CHECK(filter.update(i * 0.1, 0.2 + rate * i * 0.1, -0.1, 0.003));
    const Bearing predicted = filter.predict(8.3, 0.5);
    CHECK(std::abs(predicted.azimuth - (0.2 + rate * 8.3)) < 0.015);
    CHECK(std::abs(predicted.azimuthRate - rate) < 0.015);
}

TEST_CASE(gateRejectsOneOutlierThenRestartsAfterThree) {
    BearingFilter filter;
    CHECK(filter.update(0, 0, 0, 0.003));
    CHECK(filter.update(0.1, 0.01, 0, 0.003));
    const double before = filter.lastTime();
    CHECK(!filter.update(0.2, 1.5, 0.8, 0.003));
    CHECK(filter.lastTime() == before);
    CHECK(!filter.update(0.3, 1.5, 0.8, 0.003));
    CHECK(filter.update(0.4, 1.5, 0.8, 0.003));
    CHECK(std::abs(filter.predict(0.4, 0).azimuth - 1.5) < 1e-12);
}

TEST_CASE(coastExponentiallyDecaysVelocity) {
    BearingFilter filter;
    for (int i = 0; i <= 60; ++i) CHECK(filter.update(i * 0.1, i * 0.01, 0, 0.003));
    const double initial = std::abs(filter.predict(6, 0.2).azimuthRate);
    const double coasted = std::abs(filter.predict(8, 0.2).azimuthRate);
    CHECK(initial > 0.05);
    CHECK(coasted < initial * 0.03);
}
