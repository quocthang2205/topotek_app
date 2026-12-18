// Đo độ chính xác định vị: home, đi qua n đích, thống kê sai số. Gimbal chuyển động.
#include <algorithm>
#include <array>
#include <cmath>

#include "number.h"
#include "topotek/gimbal.h"

namespace topotek {
namespace {

struct Target {
    double yaw;
    double pitch;
};
constexpr std::array<Target, 6> kTargets{{{10, 10}, {-15, 25}, {20, 0}, {-30, 15}, {0, 5}, {25, 30}}};
constexpr int kMaxCount = 1000;

void summarizeAxis(const std::vector<BenchRow>& rows, std::optional<double> BenchRow::*error,
                   std::optional<double>& mean, std::optional<double>& max) {
    double sum = 0;
    double highest = 0;
    int count = 0;
    for (const auto& row : rows) {
        if (const auto value = row.*error) {
            sum += std::fabs(*value);
            highest = std::max(highest, std::fabs(*value));
            ++count;
        }
    }
    if (count > 0) {
        mean = sum / count;
        max = highest;
    }
}

}  // namespace

BenchSummary Gimbal::bench(const BenchOptions& options,
                           const std::function<void(const BenchRow&)>& onRow) {
    requireRange(options.count, 1, kMaxCount, "count");
    // Kiểm mọi tham số và đích trước khi gimbal nhúc nhích: không được về home rồi mới báo sai.
    checkedFineMove(options.wait);
    for (const Target& target : kTargets) {
        gotoPackets(target.yaw, target.pitch, std::nullopt, options.wait.move);
    }

    BenchSummary summary;
    if (onIoThread()) {
        summary.aborted = true;
        return summary;
    }
    std::uint64_t epoch = 0;
    {
        std::lock_guard<std::mutex> lock(motionMutex_);
        const auto& expected = options.wait.expectedEpoch;
        summary.aborted = aborted_ || (expected && motionEpoch_ != *expected);
        if (!summary.aborted) {
            epoch = ++motionEpoch_;
            ++steerEpoch_;
            summary.aborted = !sendWrite('G', "PTZ", "05");
        }
    }
    motionChanged_.notify_all();
    summary.aborted = summary.aborted || !waitWithoutNewMotion(options.homeDelay, epoch);

    for (int i = 0; i < options.count && !summary.aborted; ++i) {
        const Target& target = kTargets[static_cast<std::size_t>(i) % kTargets.size()];
        const auto start = std::chrono::steady_clock::now();
        const GotoResult result = gotoWaitFrom(target.yaw, target.pitch, options.wait, epoch, epoch);
        const std::chrono::duration<double> spent = std::chrono::steady_clock::now() - start;
        // Chờ gimbal đứng hẳn rồi mới đo sai số cuối.
        if (result.cancelled || result.sendFailed || !waitWithoutNewMotion(options.settleDelay, epoch)) {
            summary.aborted = true;
            break;
        }
        BenchRow row;
        row.targetYaw = target.yaw;
        row.targetPitch = target.pitch;
        row.corrections = result.corrections;
        row.reached = result.reached;
        row.seconds = spent.count();
        if (const auto final = attitude(options.wait.move.mode)) {
            row.yawError = final->yaw - target.yaw;
            row.pitchError = final->pitch - target.pitch;
        }
        summary.rows.push_back(row);
        summary.reached += row.reached ? 1 : 0;
        summary.averageSeconds += row.seconds;
        if (onRow) {
            onRow(row);
        }
    }

    // Bị người dùng dừng thì không tự cho gimbal chạy về home.
    if (!summary.aborted) {
        std::lock_guard<std::mutex> lock(motionMutex_);
        if (motionEpoch_ == epoch) {
            ++motionEpoch_;
            ++steerEpoch_;
            sendWrite('G', "PTZ", "05");
        }
    }
    if (!summary.rows.empty()) {
        summary.averageSeconds /= static_cast<double>(summary.rows.size());
    }
    summarizeAxis(summary.rows, &BenchRow::yawError, summary.yawMean, summary.yawMax);
    summarizeAxis(summary.rows, &BenchRow::pitchError, summary.pitchMean, summary.pitchMax);
    return summary;
}

}  // namespace topotek
