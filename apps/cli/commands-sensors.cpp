// Nhiệt độ, laser đo xa và dữ liệu định vị.
#include <atomic>

#include "context.h"
#include "frame-listener.h"

namespace cli {
namespace {

Value point(int x, int y) {
    return Value::array({x, y});
}

int temperatures(const Context& context) {
    const auto thermal = context.gimbal.temperatures(context.wait(topotek::Millis(1500)));
    Value value = Value::object();
    if (thermal) {
        value.add("max_c", thermal->maxC)
            .add("max_xy", point(thermal->maxX, thermal->maxY))
            .add("min_c", thermal->minC)
            .add("min_xy", point(thermal->minX, thermal->minY))
            .add("center_c", thermal->centerC);
    } else {
        value.add("temps", Value());
    }
    context.print(value);
    return thermal ? kOk : kFailed;
}

int temperatureRegion(const Context& context) {
    const int x = parseInteger(context.args.text(0), "x");
    const int y = parseInteger(context.args.text(1), "y");
    const int w = parseInteger(context.args.text(2, "0"), "w");
    const int h = parseInteger(context.args.text(3, "0"), "h");
    const auto raw = context.gimbal.temperatureRegion(x, y, w, h, context.wait(topotek::Millis(1500)));
    Value value = Value::object();
    context.print(value.add("raw", raw));
    return raw ? kOk : kFailed;
}

int temperatureRange(const Context& context) {
    const bool wide = parseChoice(context.args.text(0), "n", {"1", "2"}) == 1;
    return sentCode(context.gimbal.temperatureRange(wide));
}

int lrf(const Context& context) {
    using topotek::LrfMode;
    constexpr LrfMode kModes[] = {LrfMode::Single, LrfMode::Continuous, LrfMode::Stop, LrfMode::Enable};
    const auto index = parseChoice(context.args.text(0, "single"), "mode",
                                   {"single", "cont", "stop", "enable"});
    const double seconds = parseSeconds(context.args.option("--wait").value_or("3"), "--wait");
    const auto wait = context.wait(topotek::Millis(static_cast<long long>(seconds * 1000)));
    const LrfMode mode = kModes[index];

    std::atomic<int> replies{0};
    topotek::LrfResult result;
    {
        const FrameListener listener(context.gimbal, [&](const topotek::Frame& frame) {
            replies += frame.id == "LRF" ? 1 : 0;
        });
        context.interrupt.addStop(
            [&gimbal = context.gimbal] { gimbal.lrf(LrfMode::Stop, topotek::Millis(0)); });
        result = context.gimbal.lrf(mode, wait);
    }

    Value value = Value::object();
    if (mode == LrfMode::Stop) {
        // Gói LRF nhận về có thể là luồng lúc rảnh hay echo: không chứng minh được laser đã tắt.
        context.print(value.add("status", result.sent ? "sent, not confirmed" : "not sent"));
        return sentCode(result.sent);
    }
    if (result.distanceM) {
        value.add("distance_m", *result.distanceM);
        if (result.lon) {
            value.add("lon", *result.lon);
        }
        if (result.lat) {
            value.add("lat", *result.lat);
        }
    } else {
        value.add("distance_m", Value()).add("status", result.status);
    }
    context.print(value);
    // enable không đo gì: chỉ cần gimbal có trả lời.
    const bool measures = mode == LrfMode::Single || mode == LrfMode::Continuous;
    const bool answered = measures ? result.distanceM.has_value() : replies > 0;
    return result.sent && answered ? kOk : kFailed;
}

int gps(const Context& context) {
    topotek::GpsFix fix;
    fix.headingDeg = parseNumber(context.args.text(0), "heading");
    fix.lonDeg = parseNumber(context.args.text(1), "lon");
    fix.latDeg = parseNumber(context.args.text(2), "lat");
    fix.altM = parseNumber(context.args.text(3), "alt");
    return sentCode(context.gimbal.feedGps(fix));
}

int uav(const Context& context) {
    topotek::UavState state;
    state.yawDeg = parseNumber(context.args.text(0), "yaw");
    state.pitchDeg = parseNumber(context.args.text(1), "pitch");
    state.rollDeg = parseNumber(context.args.text(2), "roll");
    state.speedMps = parseNumber(context.args.text(3), "speed");
    state.trackDeg = parseNumber(context.args.text(4), "track");
    return sentCode(context.gimbal.feedUav(state));
}

int gpsText(const Context& context) {
    const double lon = parseNumber(context.args.text(0), "lon");
    const double lat = parseNumber(context.args.text(1), "lat");
    const double alt = parseNumber(context.args.text(2), "alt");
    const double heading = parseNumber(context.args.text(3), "heading");
    return sentCode(context.gimbal.feedGpsText(lon, lat, alt, heading));
}

}  // namespace

std::vector<Command> sensorCommands() {
    return {
        {"temps", "", 0, 0, {}, temperatures},
        {"tpoint", "<x> <y> [w=0] [h=0]", 2, 4, {}, temperatureRegion},
        {"trange", "1|2", 1, 1, {}, temperatureRange},
        {"lrf", "[single|cont|stop|enable] [--wait sec=3]", 0, 1, {{"--wait", true}}, lrf},
        {"gps", "<heading> <lon> <lat> <alt>", 4, 4, {}, gps},
        {"uav", "<yaw> <pitch> <roll> <speed> <track>", 5, 5, {}, uav},
        {"gpstext", "<lon> <lat> <alt> <heading>", 4, 4, {}, gpsText},
    };
}

}  // namespace cli
