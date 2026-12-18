// Kiểm chứng trực tiếp các bất biến SO(3), tia camera và động học vi phân của gimbal.
#include <cmath>
#include "test_support.h"
#include "track-math.h"

namespace {
double determinant(const trackmath::Mat3& r) {
    return r.m[0][0] * (r.m[1][1] * r.m[2][2] - r.m[1][2] * r.m[2][1]) -
           r.m[0][1] * (r.m[1][0] * r.m[2][2] - r.m[1][2] * r.m[2][0]) +
           r.m[0][2] * (r.m[1][0] * r.m[2][1] - r.m[1][1] * r.m[2][0]);
}
double matrixError(const trackmath::Mat3& a, const trackmath::Mat3& b) {
    double sum = 0;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) sum += std::pow(a.m[i][j] - b.m[i][j], 2);
    return std::sqrt(sum);
}
}

TEST_CASE(expSO3IsAProperRotationAndLogIsItsInverse) {
    for (const trackmath::Vec3 phi : {trackmath::Vec3{}, {1e-9, -2e-9, 3e-9}, {0.3, -0.7, 1.1}, {2.8, 0.1, -0.2}}) {
        const auto r = trackmath::expSO3(phi);
        CHECK(matrixError(trackmath::transpose(r) * r, {}) < 1e-12);
        CHECK(std::abs(determinant(r) - 1) < 1e-12);
        CHECK(trackmath::norm(trackmath::logSO3(r) - phi) < 1e-10);
    }
}

TEST_CASE(pixelRayAndLosErrorHaveExpectedDirection) {
    CHECK(trackmath::norm(trackmath::pixelRay(0, 0, 60, 1) - trackmath::Vec3{0, 0, 1}) < 1e-12);
    const auto right = trackmath::pixelRay(0.5, 0, 60, 1);
    CHECK(std::abs(right.x / right.z - std::tan(30.0 / kDegPerRad)) < 1e-12);
    CHECK(trackmath::losError(right).y > 0);
    CHECK(trackmath::losError(trackmath::pixelRay(0, 0.3, 60, 1)).x < 0);
}

TEST_CASE(jointRatesStayFiniteAndReverseYawPastStraightDown) {
    for (const double pitch : {0.0, 85.0, 90.0, 120.0}) {
        const auto rates = trackmath::jointRates({0.2, 0.4, 0}, pitch);
        CHECK(std::isfinite(rates.yaw) && std::isfinite(rates.pitch));
    }
    CHECK(trackmath::jointRates({0, 1, 0}, 0).yaw > 0);
    CHECK(std::abs(trackmath::jointRates({0, 1, 0}, 90).yaw) < 1e-12);
    CHECK(trackmath::jointRates({0, 1, 0}, 120).yaw < 0);
}

TEST_CASE(jointRatesAgreeWithCameraRotationFiniteDifference) {
    constexpr double dt = 1e-7;
    for (const double pitch : {-40.0, 0.0, 65.0, 120.0}) {
        const trackmath::Vec3 wanted{0.2, -0.3, 0};
        const auto q = trackmath::jointRates(wanted, pitch);
        const auto first = trackmath::cameraToWorld(13, pitch);
        const auto second = trackmath::cameraToWorld(13 + q.yaw * dt * kDegPerRad, pitch + q.pitch * dt * kDegPerRad);
        const auto measured = (1.0 / dt) * trackmath::logSO3(trackmath::transpose(first) * second);
        // Sai phân phải khớp đúng chuyển động khớp đã chọn, kể cả khi DLS chủ động giảm thành phần yaw.
        CHECK(std::abs(measured.x + q.pitch) < 1e-6);
        CHECK(std::abs(measured.y - std::cos(pitch / kDegPerRad) * q.yaw) < 1e-6);
        // Quay yaw khi camera đang chúi còn tạo roll quang học; jointRates cố ý bỏ thành phần này vì không đổi LOS.
    }
}
