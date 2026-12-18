// Đi tới góc và bù sai số: ở chế độ gyro, yaw của KHT30B thiếu 12-17% quãng đường.
#include <algorithm>
#include <cmath>

#include "number.h"
#include "topotek/gimbal.h"

namespace topotek {
namespace {

constexpr double kSettledDeg = 0.05;
constexpr double kCorrectionWindowDeg = 10.0;  // lệnh bù không lệch đích quá mức này

double correctedCommand(double command, double error, double target, double low, double high,
                        bool force) {
    double value = std::clamp(command + error, target - kCorrectionWindowDeg,
                              target + kCorrectionWindowDeg);
    // Đích gần biên: lệnh bù không được vượt giới hạn phần mềm.
    if (!force) {
        value = std::clamp(value, low, high);
    }
    return std::clamp(value, kMinEncodableAngle, kMaxEncodableAngle);
}

}  // namespace

std::uint64_t Gimbal::motionEpoch() {
    std::lock_guard<std::mutex> lock(motionMutex_);
    return motionEpoch_;
}

std::uint64_t Gimbal::steerEpoch() {
    std::lock_guard<std::mutex> lock(motionMutex_);
    return steerEpoch_;
}

bool Gimbal::motionUnchanged(std::uint64_t epoch) {
    std::lock_guard<std::mutex> lock(motionMutex_);
    return motionEpoch_ == epoch;
}

bool Gimbal::waitWithoutNewMotion(Millis duration, std::uint64_t epoch) {
    std::unique_lock<std::mutex> lock(motionMutex_);
    return !motionChanged_.wait_for(lock, duration, [&] { return motionEpoch_ != epoch; });
}

bool Gimbal::sendGotoIfUnchanged(double yaw, double pitch, const MoveOptions& move,
                                 std::optional<std::uint64_t> expected, std::uint64_t& epoch,
                                 bool& failed) {
    const auto packets = gotoPackets(yaw, pitch, std::nullopt, move);
    bool proceed = false;
    {
        std::lock_guard<std::mutex> lock(motionMutex_);
        // Kiểm và gửi trong cùng một khóa: stop() không thể lọt vào giữa rồi bị lệnh bù ghi đè.
        proceed = !aborted_ && (!expected || motionEpoch_ == *expected);
        if (proceed) {
            epoch = ++motionEpoch_;
            ++steerEpoch_;
            for (const auto& packet : packets) {
                failed = !sendPacket(packet) || failed;
            }
        }
    }
    motionChanged_.notify_all();
    return proceed;
}

GotoResult Gimbal::gotoWait(double yaw, double pitch, const GotoWaitOptions& options) {
    std::uint64_t epoch = 0;
    return gotoWaitFrom(yaw, pitch, options, options.expectedEpoch, epoch);
}

MoveOptions Gimbal::checkedFineMove(const GotoWaitOptions& options) {
    MoveOptions fine = options.move;
    fine.speed = options.fineSpeed.value_or(options.move.speed);
    requireRange(fine.speed, 1, 99, "fine speed");
    if (!(options.toleranceDeg > 0)) {
        throw std::invalid_argument("tolerance must be positive");
    }
    return fine;
}

GotoResult Gimbal::gotoWaitFrom(double yaw, double pitch, const GotoWaitOptions& options,
                                std::optional<std::uint64_t> expectedEpoch, std::uint64_t& epoch) {
    const MoveOptions fine = checkedFineMove(options);
    GotoResult result;
    // Trong callback thì không đọc được góc, nên không được cho gimbal chạy.
    if (onIoThread()) {
        result.cancelled = true;
        return result;
    }
    if (!sendGotoIfUnchanged(yaw, pitch, options.move, expectedEpoch, epoch, result.sendFailed)) {
        result.cancelled = true;
        return result;
    }
    double commandYaw = yaw;
    double commandPitch = pitch;
    std::optional<Attitude> previous;
    const auto deadline = std::chrono::steady_clock::now() + options.timeout;
    while (!result.sendFailed && std::chrono::steady_clock::now() < deadline) {
        const bool undisturbed = waitWithoutNewMotion(options.pollInterval, epoch);
        const auto now = undisturbed ? attitude(options.move.mode, options.attitudeTimeout) : std::nullopt;
        if (!motionUnchanged(epoch)) {
            result.cancelled = true;
            break;
        }
        if (!now) {
            continue;
        }
        result.attitude = now;
        const double errorYaw = yaw - now->yaw;
        const double errorPitch = pitch - now->pitch;
        if (std::fabs(errorYaw) <= options.toleranceDeg && std::fabs(errorPitch) <= options.toleranceDeg) {
            result.reached = true;
            break;
        }
        const bool settled = previous && std::fabs(now->yaw - previous->yaw) < kSettledDeg &&
                             std::fabs(now->pitch - previous->pitch) < kSettledDeg;
        if (!settled || result.corrections >= options.retries) {
            previous = now;
            continue;
        }
        const Limits& limits = options_.limits;
        commandYaw = correctedCommand(commandYaw, errorYaw, yaw, limits.yawMin, limits.yawMax, fine.force);
        commandPitch = correctedCommand(commandPitch, errorPitch, pitch, limits.pitchMin,
                                        limits.pitchMax, fine.force);
        if (!sendGotoIfUnchanged(commandYaw, commandPitch, fine, epoch, epoch, result.sendFailed)) {
            result.cancelled = true;
            break;
        }
        ++result.corrections;
        previous.reset();
    }
    return result;
}

}  // namespace topotek
