// Lệnh ảnh, ghi hình và bộ mã hóa.
#include <iostream>

#include "context.h"

namespace cli {
namespace {

// pip và palette nhận mã như bản Python: 2 ký tự hex ("0A" là kiểu kế tiếp).
int pip(const Context& context) {
    const int mode = parseInteger(context.args.text(0, "0A"), "v", 16);
    return context.gimbal.pip(mode) ? context.readBack({{"pip", 'D', "PIP"}}) : kFailed;
}

int palette(const Context& context) {
    const int index = parseInteger(context.args.text(0, "0A"), "v", 16);
    return context.gimbal.palette(index) ? context.readBack({{"palette", 'D', "IMG"}}) : kFailed;
}

int day(const Context& context) { return sentCode(context.gimbal.day()); }
int night(const Context& context) { return sentCode(context.gimbal.night()); }

int iso(const Context& context) {
    const auto level = parseChoice(context.args.text(0), "level", {"auto", "100", "200", "400", "800", "1600"});
    return sentCode(context.gimbal.iso(static_cast<int>(level)));
}

// REC và CAP: gimbal tự gửi phản hồi kèm số file.
int printFeedback(const Context& context, const std::optional<topotek::FileFeedback>& feedback,
                  const char* successKey) {
    Value value = Value::object();
    if (feedback) {
        value.add(successKey, feedback->success)
            .add("file_id", static_cast<long long>(feedback->fileId));
    } else {
        value.add("feedback", Value()).add("note", "no feedback (is a card inserted?)");
    }
    context.print(value);
    return feedback ? kOk : kFailed;
}

int record(const Context& context) {
    using topotek::RecordAction;
    constexpr RecordAction kActions[] = {RecordAction::Stop, RecordAction::Start, RecordAction::Toggle};
    const auto index = parseChoice(context.args.text(0, "toggle"), "v", {"off", "on", "toggle"});
    if (index != 0) {
        const auto sd = context.gimbal.sdInfo(context.wait(topotek::Millis(1500)));
        if (sd.cardPresent == false) {
            Value value = Value::object();
            context.print(value.add("card_present", false).add("note", "gimbal reports no TF card"));
            return kFailed;
        }
    }
    const auto feedback = context.gimbal.record(kActions[index], context.wait(topotek::Millis(2000)));
    if (!feedback) {
        const auto state = context.gimbal.recordingState(context.wait(topotek::Millis(1500)));
        Value value = Value::object();
        value.add("feedback", Value()).add("recording", state);
        if (!state) {
            value.add("note", "no file reply; recording state could not be read");
        } else {
            value.add("note", *state ? "gimbal reports recording" : "gimbal reports not recording");
        }
        context.print(value);
        return state && (index == 2 || *state == (index == 1)) ? kOk : kFailed;
    }
    const int result = printFeedback(context, feedback, "recording");
    // Máy báo trạng thái ngược với yêu cầu thì lệnh không thành công.
    if (feedback && index != 2 && feedback->success != (index == 1)) {
        return kFailed;
    }
    return result;
}

int snap(const Context& context) {
    const auto index = parseChoice(context.args.text(0, "1"), "kind", {"1", "2", "3", "5"});
    using topotek::SnapKind;
    constexpr SnapKind kKinds[] = {SnapKind::VisibleAndThermal, SnapKind::Visible, SnapKind::Thermal,
                                   SnapKind::WithTemperature};
    const auto sd = context.gimbal.sdInfo(context.wait(topotek::Millis(1500)));
    if (sd.cardPresent == false) {
        Value value = Value::object();
        context.print(value.add("card_present", false).add("note", "gimbal reports no TF card"));
        return kFailed;
    }
    const auto feedback = context.gimbal.snap(kKinds[index], context.wait(topotek::Millis(2000)));
    const int code = printFeedback(context, feedback, "ok");
    return feedback && !feedback->success ? kFailed : code;
}

int rotate(const Context& context) {
    const int degrees = parseChoice(context.args.text(0), "deg", {"0", "180"}) == 0 ? 0 : 180;
    return context.gimbal.rotate(degrees) ? context.readBack({{"rot", 'D', "ROT"}}) : kFailed;
}

int resolution(const Context& context) {
    const int target = parseInteger(context.args.text(0), "target");
    const int value = parseInteger(context.args.text(1), "res");
    return context.gimbal.resolution(target, value) ? context.readBack({{"vid", 'D', "VID"}}) : kFailed;
}

int bitrate(const Context& context) {
    const std::string value = context.args.text(0);
    if (value == "read") {
        const auto current = context.gimbal.readBitrate();
        Value result = Value::object();
        context.print(result.add("bitrate", current));
        return current ? kOk : kFailed;
    }
    const int number = parseInteger(value, "value");
    const bool sent = context.args.flag("--mbps") ? context.gimbal.bitrateMbps(number)
                                                  : context.gimbal.bitrateKbps(number);
    return sent ? context.readBack({{"bit", 'D', "BIT"}}) : kFailed;
}

int codec(const Context& context) {
    const int stream = parseInteger(context.args.text(0), "stream");
    const bool h265 = parseChoice(context.args.text(1), "codec", {"h264", "h265"}) == 1;
    return sentCode(context.gimbal.codec(stream, h265));
}

int fog(const Context& context) {
    using topotek::FogMode;
    constexpr FogMode kModes[] = {FogMode::Off, FogMode::Auto, FogMode::Manual};
    const auto index = parseChoice(context.args.text(0), "mode", {"off", "auto", "manual"});
    const int intensity = parseInteger(context.args.text(1, "0"), "intensity");
    return context.gimbal.fog(kModes[index], intensity) ? context.readBack({{"fog", 'D', "DFG"}})
                                                        : kFailed;
}

}  // namespace

std::vector<Command> imageCommands() {
    return {
        {"pip", "[v=0A]", 0, 1, {}, pip},
        {"palette", "[v=0A]", 0, 1, {}, palette},
        {"day", "", 0, 0, {}, day},
        {"night", "", 0, 0, {}, night},
        {"iso", "auto|100|200|400|800|1600", 1, 1, {}, iso},
        {"rec", "[on|off|toggle]", 0, 1, {}, record},
        {"snap", "[1|2|3|5]", 0, 1, {}, snap},
        {"rotate", "0|180", 1, 1, {}, rotate},
        {"res", "<target 0..2> <res 0..3>", 2, 2, {}, resolution},
        {"bitrate", "<kbps> | <1..8> --mbps | read", 1, 1, {{"--mbps"}}, bitrate},
        {"codec", "<stream> h264|h265", 2, 2, {}, codec},
        {"fog", "off|auto|manual [intensity 0..255]", 1, 2, {}, fog},
    };
}

}  // namespace cli
