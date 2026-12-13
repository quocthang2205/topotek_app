// Lệnh làm gimbal chuyển động.
#include <optional>
#include <stdexcept>

#include "context.h"

namespace cli {
namespace {

topotek::MoveOptions moveOptions(const Context& context) {
    topotek::MoveOptions move;
    move.speed = parseInteger(context.args.option("--speed").value_or("30"), "speed");
    const auto mode = context.args.option("--mode").value_or("gyro");
    move.mode = parseChoice(mode, "--mode", {"gyro", "enc"}) == 0 ? topotek::AngleMode::Gyro
                                                                  : topotek::AngleMode::Encoder;
    move.force = context.force;
    return move;
}

int stop(const Context& context) { return sentCode(context.gimbal.stop()); }
int home(const Context& context) { return sentCode(context.gimbal.home()); }
int down90(const Context& context) { return sentCode(context.gimbal.down90()); }

int goTo(const Context& context) {
    const double yaw = parseNumber(context.args.text(0), "yaw");
    const double pitch = parseNumber(context.args.text(1), "pitch");
    topotek::GotoWaitOptions options;
    options.move = moveOptions(context);
    options.toleranceDeg = parseNumber(context.args.option("--tol").value_or("0.2"), "--tol");
    if (const auto fine = context.args.option("--fine-speed")) {
        options.fineSpeed = parseInteger(*fine, "--fine-speed");
    }
    if (!context.args.flag("--wait")) {
        return sentCode(context.gimbal.goTo(yaw, pitch, std::nullopt, options.move));
    }
    options.timeout = context.wait(options.timeout);
    const auto result = context.gimbal.gotoWait(yaw, pitch, options);
    Value value = Value::object();
    value.add("reached", result.reached).add("corrections", result.corrections);
    if (result.attitude) {
        value.add("yaw", result.attitude->yaw)
            .add("pitch", result.attitude->pitch)
            .add("roll", result.attitude->roll);
    }
    context.print(value);
    return result.reached ? kOk : kFailed;
}

int singleAxis(const Context& context, bool isYaw) {
    const double degrees = parseNumber(context.args.text(0), "deg");
    const std::optional<double> none;
    return sentCode(context.gimbal.goTo(isYaw ? std::optional<double>(degrees) : none,
                                        isYaw ? none : std::optional<double>(degrees), none,
                                        moveOptions(context)));
}

int yaw(const Context& context) { return singleAxis(context, true); }
int pitch(const Context& context) { return singleAxis(context, false); }

int rate(const Context& context) {
    const int yawSpeed = parseRange(context.args.text(0), "yaw", -99, 99);
    const int pitchSpeed = parseRange(context.args.text(1), "pitch", -99, 99);
    const double seconds = parseSeconds(context.args.text(2, "1"), "sec");
    const bool started = context.gimbal.rate(yawSpeed, pitchSpeed);
    if (started) {
        context.sleep(seconds);
    }
    // Dừng cả khi gửi lỗi: gói chạy có thể đã đi một phần.
    const bool stopped = context.gimbal.stop();
    return sentCode(started && stopped);
}

int jog(const Context& context) {
    constexpr topotek::JogDir kDirs[] = {topotek::JogDir::Up, topotek::JogDir::Down, topotek::JogDir::Left,
                                         topotek::JogDir::Right};
    const auto index = parseChoice(context.args.text(0), "direction", {"up", "down", "left", "right"});
    const double seconds = parseSeconds(context.args.text(1, "0.5"), "sec");
    const bool started = context.gimbal.jog(kDirs[index]);
    if (started) {
        context.sleep(seconds);
    }
    const bool stopped = context.gimbal.stop();
    return sentCode(started && stopped);
}

int motor(const Context& context) {
    const bool on = parseChoice(context.args.text(0), "state", {"off", "on"}) == 1;
    if (!context.gimbal.motor(on)) {
        return kFailed;
    }
    return context.readBack({{"motor", 'G', "GMS"}});
}

int yawMode(const Context& context) {
    constexpr topotek::YawMode kModes[] = {topotek::YawMode::Lock, topotek::YawMode::Follow,
                                           topotek::YawMode::Toggle};
    const auto index = parseChoice(context.args.text(0), "mode", {"lock", "follow", "toggle"});
    return sentCode(context.gimbal.yawMode(kModes[index]));
}

int calibrate(const Context& context) {
    if (!context.args.flag("--yes")) {
        throw std::invalid_argument(
            "calibration can move the gimbal; keep it still and add --yes to confirm");
    }
    return sentCode(context.gimbal.calibrate());
}

}  // namespace

std::vector<Command> motionCommands() {
    const std::vector<OptionSpec> move = {{"--speed", true}, {"--mode", true}};
    return {
        {"stop", "", 0, 0, {}, stop},
        {"home", "", 0, 0, {}, home},
        {"down90", "", 0, 0, {}, down90},
        {"goto", "<yaw> <pitch> [--speed N] [--mode gyro|enc] [--wait] [--tol D] [--fine-speed N]",
         2, 2, {{"--speed", true}, {"--mode", true}, {"--wait"}, {"--tol", true}, {"--fine-speed", true}}, goTo},
        {"yaw", "<deg> [--speed N] [--mode gyro|enc]", 1, 1, move, yaw},
        {"pitch", "<deg> [--speed N] [--mode gyro|enc]", 1, 1, move, pitch},
        {"rate", "<yaw> <pitch> [sec=1]", 2, 3, {}, rate},
        {"jog", "up|down|left|right [sec=0.5]", 1, 2, {}, jog},
        {"motor", "on|off", 1, 1, {}, motor},
        {"ymode", "lock|follow|toggle", 1, 1, {}, yawMode},
        {"calibrate", "--yes", 0, 0, {{"--yes"}}, calibrate},
    };
}

}  // namespace cli
