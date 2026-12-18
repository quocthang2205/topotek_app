// Phép quay, tia nhìn và đổi vận tốc góc của camera ra tốc độ khớp. Không phụ thuộc Qt.
// Hệ thế giới: X trước (lúc gimbal ở yaw 0), Y trái, Z lên. Hệ camera: x sang phải ảnh, y xuống dưới, z theo trục quang.
// Góc theo gimbal: yaw dương là quay phải, pitch dương là chúi xuống, đơn vị độ.
#pragma once

#include <algorithm>
#include <cmath>

#include "camera-view.h"

namespace trackmath {

struct Vec3 {
    double x = 0;
    double y = 0;
    double z = 0;
};

inline Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(double k, const Vec3& v) { return {k * v.x, k * v.y, k * v.z}; }
inline double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double norm(const Vec3& v) { return std::sqrt(dot(v, v)); }

struct Mat3 {
    double m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
};

inline Mat3 operator*(const Mat3& a, const Mat3& b) {
    Mat3 out;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            out.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
        }
    }
    return out;
}

inline Vec3 operator*(const Mat3& a, const Vec3& v) {
    return {a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z, a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
            a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z};
}

inline Mat3 transpose(const Mat3& a) {
    Mat3 out;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            out.m[i][j] = a.m[j][i];
        }
    }
    return out;
}

// Vector quay (trục nhân góc, rad) ra ma trận quay (Rodrigues).
inline Mat3 expSO3(const Vec3& phi) {
    const double angle = norm(phi);
    // Góc rất nhỏ thì dùng khai triển Taylor, tránh chia cho số gần 0.
    const double a = angle < 1e-6 ? 1.0 - angle * angle / 6.0 : std::sin(angle) / angle;
    const double b = angle < 1e-6 ? 0.5 - angle * angle / 24.0 : (1.0 - std::cos(angle)) / (angle * angle);
    const double k[3][3] = {{0, -phi.z, phi.y}, {phi.z, 0, -phi.x}, {-phi.y, phi.x, 0}};
    Mat3 out;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            const double square = k[i][0] * k[0][j] + k[i][1] * k[1][j] + k[i][2] * k[2][j];
            out.m[i][j] += a * k[i][j] + b * square;
        }
    }
    return out;
}

// Ngược của expSO3, đúng cho góc quay nhỏ hơn 180°.
inline Vec3 logSO3(const Mat3& r) {
    const double c = std::clamp((r.m[0][0] + r.m[1][1] + r.m[2][2] - 1.0) / 2.0, -1.0, 1.0);
    const Vec3 skew{r.m[2][1] - r.m[1][2], r.m[0][2] - r.m[2][0], r.m[1][0] - r.m[0][1]};
    // atan2 giữ độ chính xác ở góc nhỏ, chỗ acos mất gần hết chữ số.
    const double s = norm(skew) / 2.0;
    const double angle = std::atan2(s, c);
    const double k = angle < 1e-6 ? 0.5 * (1.0 + angle * angle / 6.0) : angle / (2.0 * s);
    return k * skew;
}

// R_WC = Rz(-yaw) · Rx(roll) · Ry(pitch) · R_3C.
inline Mat3 cameraToWorld(double yawDeg, double pitchDeg, double rollDeg = 0) {
    Mat3 mount;
    const double rows[3][3] = {{0, 0, 1}, {-1, 0, 0}, {0, -1, 0}};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            mount.m[i][j] = rows[i][j];
        }
    }
    return expSO3({0, 0, -yawDeg / kDegPerRad}) * expSO3({rollDeg / kDegPerRad, 0, 0}) *
           expSO3({0, pitchDeg / kDegPerRad, 0}) * mount;
}

// Điểm trên hình (lệch so với giữa, đơn vị bề rộng hình, phải và xuống là dương) ra tia đơn vị trong hệ camera.
inline Vec3 pixelRay(double x, double y, double fovDeg, double zoom) {
    const Vec3 ray{viewSlope(x, fovDeg, zoom), viewSlope(y, fovDeg, zoom), 1.0};
    return (1.0 / norm(ray)) * ray;
}

// Vector trục-góc (rad) quay trục quang tới tia ray, cả hai trong hệ camera.
inline Vec3 losError(const Vec3& ray) {
    const Vec3 axis = cross({0, 0, 1}, ray);
    const double s = norm(axis);
    const double angle = std::atan2(s, ray.z);
    if (s < 1e-9) {
        // Vật ở đúng sau lưng: trục nào cũng được, chọn quay ngang.
        return ray.z > 0 ? axis : Vec3{0, angle, 0};
    }
    return (angle / s) * axis;
}

struct JointRates {
    double yaw = 0;
    double pitch = 0;
};

// Vận tốc góc camera (hệ camera) ra tốc độ yaw và pitch, cùng đơn vị với đầu vào. Phần quay quanh trục quang bỏ qua
// vì không làm đổi hướng nhìn. Nhìn gần thẳng đứng thì yaw không dịch được hình theo chiều ngang: dùng bình phương tối
// thiểu có giảm chấn để tốc độ yaw không vọt lên vô hạn.
inline JointRates jointRates(const Vec3& omegaCamera, double pitchDeg) {
    constexpr double kNearSingular = 0.2;  // |cos pitch| dưới mức này (hơn khoảng 78°) thì giảm chấn
    constexpr double kMaxDamping = 0.2;
    const double c = std::cos(pitchDeg / kDegPerRad);
    double damping = 0;
    if (std::abs(c) < kNearSingular) {
        const double ratio = std::abs(c) / kNearSingular;
        damping = kMaxDamping * kMaxDamping * (1.0 - ratio * ratio);
    }
    return {c * omegaCamera.y / (c * c + damping), -omegaCamera.x};
}

}  // namespace trackmath
