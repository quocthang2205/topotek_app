// Lệnh ống kính: zoom, focus, khẩu độ, zoom số.
#include <stdexcept>

#include "context.h"

namespace cli {
namespace {

using topotek::DzoomStep;

// Chạy một chuyển động trong `seconds` rồi gửi dừng. `stop` cũng được gọi khi bị Ctrl+C.
template <typename Start, typename Stop>
bool holdFor(const Context& context, double seconds, const Start& start, const Stop& stop) {
    context.interrupt.addStop(stop);
    const bool started = start();
    if (started) {
        context.sleep(seconds);
    }
    const bool stopped = stop();
    return started && stopped;
}

int zoom(const Context& context) {
    const bool in = parseChoice(context.args.text(0), "dir", {"out", "in"}) == 1;
    const double seconds = parseSeconds(context.args.text(1, "1"), "sec");
    auto& gimbal = context.gimbal;
    const bool sent = holdFor(
        context, seconds,
        [&] { return gimbal.zoom(in ? topotek::ZoomDir::In : topotek::ZoomDir::Out); },
        [&gimbal] { return gimbal.zoom(topotek::ZoomDir::Stop); });
    return sent ? context.readBack({{"zoom_pos", 'M', "ZOM", true}}) : kFailed;
}

int focus(const Context& context) {
    using topotek::FocusAction;
    constexpr FocusAction kActions[] = {FocusAction::Near, FocusAction::Far, FocusAction::Auto,
                                        FocusAction::Manual};
    const auto index = parseChoice(context.args.text(0), "dir", {"near", "far", "auto", "manual"});
    const double seconds = parseSeconds(context.args.text(1, "1"), "sec");
    auto& gimbal = context.gimbal;
    const FocusAction action = kActions[index];
    if (action == FocusAction::Auto || action == FocusAction::Manual) {
        return sentCode(gimbal.focus(action));  // đổi chế độ, không phải chuyển động
    }
    const bool sent = holdFor(context, seconds, [&] { return gimbal.focus(action); },
                              [&gimbal] { return gimbal.focus(FocusAction::Stop); });
    return sent ? context.readBack({{"focus_pos", 'M', "FOC", true}}) : kFailed;
}

int aperture(const Context& context) {
    using topotek::ApertureAction;
    constexpr ApertureAction kActions[] = {ApertureAction::Stop, ApertureAction::Less,
                                           ApertureAction::More};
    const auto index = parseChoice(context.args.text(0), "dir", {"stop", "less", "more"});
    const double seconds = parseSeconds(context.args.text(1, "1"), "sec");
    auto& gimbal = context.gimbal;
    const ApertureAction action = kActions[index];
    if (action == ApertureAction::Stop) {
        return sentCode(gimbal.aperture(action));
    }
    // Thư viện dừng khẩu độ khi thoát, nên CLI phải giữ tiến trình sống trong lúc khẩu độ chạy.
    return sentCode(holdFor(context, seconds, [&] { return gimbal.aperture(action); },
                            [&gimbal] { return gimbal.aperture(ApertureAction::Stop); }));
}

int zoomPosition(const Context& context) {
    const auto position = context.gimbal.zoomPosition();
    Value value = Value::object();
    context.print(value.add("zoom_pos", position));
    return position ? kOk : kFailed;
}

int focusPosition(const Context& context) {
    const auto position = context.gimbal.focusPosition();
    Value value = Value::object();
    context.print(value.add("focus_pos", position));
    return position ? kOk : kFailed;
}

int zoomFocus(const Context& context) {
    const auto field = [](const std::string& text, const char* name) -> std::optional<int> {
        return text == "N" ? std::nullopt : std::optional<int>(parseInteger(text, name));
    };
    const auto zoomValue = field(context.args.text(0), "zoom");
    const auto focusValue = field(context.args.text(1, "N"), "focus");
    if (!context.gimbal.setZoomFocus(zoomValue, focusValue)) {
        return kFailed;
    }
    return context.readBack({{"zoom_pos", 'M', "ZOM", true}, {"focus_pos", 'M', "FOC", true}});
}

int magnification(const Context& context) {
    if (context.args.positional.empty()) {
        const auto times = context.gimbal.magnification();
        Value value = Value::object();
        context.print(value.add("mag", times));
        return times ? kOk : kFailed;
    }
    if (!context.gimbal.setMagnification(parseNumber(context.args.text(0), "x"))) {
        return kFailed;
    }
    return context.readBack({{"mul", 'M', "MUL"}});
}

int readDigitalZoom(const Context& context) {
    const auto info = context.gimbal.readDigitalZoom();
    Value value = Value::object();
    if (!info) {
        value.add("dzoom", Value());
    } else if (info->thermalX && info->visibleX) {
        // Tên khóa giữ như bản Python (termal = nhiệt, gorunur = ảnh thường).
        value.add("termal_x", *info->thermalX).add("gorunur_x", *info->visibleX);
    } else {
        value.add("raw", info->raw);
    }
    context.print(value);
    return info ? kOk : kFailed;
}

int digitalZoom(const Context& context) {
    if (context.args.text(0) == "read" && context.args.positional.size() == 1) {
        return readDigitalZoom(context);
    }
    const int camera = parseRange(context.args.text(0), "cam", 0, 9);
    const std::string what = context.args.text(1);
    if (what.empty()) {
        throw std::invalid_argument("usage: dzoom <cam> <x|up|down|hold-up|hold-down|stop> or dzoom read");
    }
    const bool holds = what == "hold-up" || what == "hold-down";
    if (context.args.positional.size() > 2 && !holds) {
        throw std::invalid_argument("sec only applies to hold-up and hold-down");
    }
    const double seconds = parseSeconds(context.args.text(2, "1"), "sec");
    auto& gimbal = context.gimbal;
    bool sent = false;
    if (holds) {
        const auto step = what == "hold-up" ? DzoomStep::HoldUp : DzoomStep::HoldDown;
        sent = holdFor(context, seconds, [&] { return gimbal.digitalZoomStep(camera, step); },
                       [&gimbal, camera] { return gimbal.digitalZoomStep(camera, DzoomStep::Stop); });
    } else if (what == "up" || what == "down" || what == "stop") {
        const auto step = what == "up" ? DzoomStep::Up
                          : what == "down" ? DzoomStep::Down : DzoomStep::Stop;
        sent = gimbal.digitalZoomStep(camera, step);
    } else {
        sent = gimbal.digitalZoom(camera, parseNumber(what, "x"));
    }
    return sent ? context.readBack({{"dzm", 'D', "DZM"}}) : kFailed;
}

}  // namespace

std::vector<Command> lensCommands() {
    return {
        {"zoom", "in|out [sec=1]", 1, 2, {}, zoom},
        {"focus", "near|far|auto|manual [sec=1]", 1, 2, {}, focus},
        {"zoompos", "", 0, 0, {}, zoomPosition},
        {"focuspos", "", 0, 0, {}, focusPosition},
        {"zfp", "<zoom|N> [focus|N]", 1, 2, {}, zoomFocus},
        {"mag", "[x]", 0, 1, {}, magnification},
        {"dzoom", "read | <cam> <x|up|down|stop> | <cam> hold-up|hold-down [sec=1]", 1, 3, {}, digitalZoom},
        {"aperture", "stop|less|more [sec=1]", 1, 2, {}, aperture},
    };
}

}  // namespace cli
