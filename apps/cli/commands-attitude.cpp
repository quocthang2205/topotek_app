// Đọc góc (attitude, watch) và đo độ chính xác định vị (bench, gimbal chuyển động).
#include <atomic>
#include <chrono>
#include <cmath>
#include <iostream>

#include "context.h"
#include "frame-listener.h"

namespace cli {
namespace {

double rounded(double value, int decimals) {
    const double scale = std::pow(10.0, decimals);
    return std::round(value * scale) / scale;
}

Value roundedOrNull(const std::optional<double>& value) {
    return value ? Value(rounded(*value, 2)) : Value();
}

Value angles(const std::optional<topotek::Attitude>& attitude) {
    if (!attitude) {
        return Value();
    }
    Value value = Value::object();
    return value.add("yaw", attitude->yaw).add("pitch", attitude->pitch).add("roll", attitude->roll);
}

int attitude(const Context& context) {
    const auto timeout = context.wait(topotek::Millis(1500));
    const auto gyro = context.gimbal.attitude(topotek::AngleMode::Gyro, timeout);
    const auto encoder = context.gimbal.attitude(topotek::AngleMode::Encoder, timeout);
    Value result = Value::object();
    context.print(result.add("gyro", angles(gyro)).add("enc", angles(encoder)));
    return gyro && encoder ? kOk : kFailed;
}

int watch(const Context& context) {
    const double seconds = parseSeconds(context.args.text(0, "10"), "sec", 86400);
    const bool verbose = context.args.flag("--verbose");
    std::atomic<int> samples{0};
    bool sent = false;
    {
        const FrameListener listener(context.gimbal, [&](const topotek::Frame& frame) {
            const auto sample = topotek::attitudeFromFrame(frame);
            if (sample) {
                const double now = std::chrono::duration<double>(
                                       std::chrono::system_clock::now().time_since_epoch())
                                       .count();
                Value row = Value::object();
                row.add("t", rounded(now, 3))
                    .add("kind", sample->mode == topotek::AngleMode::Gyro ? "gyro" : "enc")
                    .add("yaw", sample->attitude.yaw)
                    .add("pitch", sample->attitude.pitch)
                    .add("roll", sample->attitude.roll);
                context.printJson(row);
                ++samples;
            } else if (verbose) {
                Value row = Value::object();
                context.printJson(row.add("ident", frame.id).add("data", frame.data));
            }
        });
        context.interrupt.addStop([&gimbal = context.gimbal] { gimbal.stream(false); });
        sent = context.gimbal.stream(true);
        // Chia nhỏ để dừng ngay khi đầu đọc đóng ống (watch | head).
        double left = seconds;
        while (sent && !context.dryRun && left > 0 && std::cout.good() &&
               context.interrupt.signalNumber() == 0) {
            context.sleep(std::min(left, 0.1));
            left -= 0.1;
        }
        sent = context.gimbal.stream(false) && sent;
    }
    return sent && samples > 0 ? kOk : kFailed;
}

int bench(const Context& context) {
    topotek::BenchOptions options;
    options.count = parseInteger(context.args.option("--n").value_or("6"), "--n");
    options.wait.move.speed = parseInteger(context.args.option("--speed").value_or("30"), "speed");
    const auto mode = context.args.option("--mode").value_or("gyro");
    options.wait.move.mode = parseChoice(mode, "--mode", {"gyro", "enc"}) == 0
                                 ? topotek::AngleMode::Gyro
                                 : topotek::AngleMode::Encoder;
    options.wait.move.force = context.force;
    options.wait.toleranceDeg = parseNumber(context.args.option("--tol").value_or("0.2"), "--tol");
    if (const auto fine = context.args.option("--fine-speed")) {
        options.wait.fineSpeed = parseInteger(*fine, "--fine-speed");
    }
    options.homeDelay = context.wait(options.homeDelay);
    options.settleDelay = context.wait(options.settleDelay);
    options.wait.timeout = context.wait(options.wait.timeout);

    bool allRead = true;
    const auto summary = context.gimbal.bench(options, [&](const topotek::BenchRow& row) {
        allRead = allRead && row.yawError && row.pitchError;
        Value value = Value::object();
        value.add("target", Value::array({row.targetYaw, row.targetPitch}))
            .add("yaw_err", roundedOrNull(row.yawError))
            .add("pitch_err", roundedOrNull(row.pitchError))
            .add("corrections", row.corrections)
            .add("reached", row.reached)
            .add("sec", rounded(row.seconds, 1));
        context.printJson(value);
    });
    Value value = Value::object();
    value.add("mode", mode)
        .add("tol", options.wait.toleranceDeg)
        .add("n", static_cast<int>(summary.rows.size()))
        .add("yaw_mean", roundedOrNull(summary.yawMean))
        .add("yaw_max", roundedOrNull(summary.yawMax))
        .add("pitch_mean", roundedOrNull(summary.pitchMean))
        .add("pitch_max", roundedOrNull(summary.pitchMax))
        .add("reached", summary.reached)
        .add("avg_sec", rounded(summary.averageSeconds, 1));
    context.print(value);
    // Chỉ báo lỗi khi bài đo không chạy đủ hoặc không đọc được góc; độ chính xác không được chấm ở đây.
    return !summary.aborted && allRead ? kOk : kFailed;
}

}  // namespace

std::vector<Command> attitudeCommands() {
    return {
        {"attitude", "", 0, 0, {}, attitude},
        {"watch", "[sec=10]", 0, 1, {}, watch},
        {"bench", "[--n N] [--tol D] [--speed N] [--fine-speed N] [--mode gyro|enc]", 0, 0,
         {{"--n", true}, {"--tol", true}, {"--speed", true}, {"--fine-speed", true}, {"--mode", true}}, bench},
    };
}

}  // namespace cli
