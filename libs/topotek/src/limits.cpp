#include "topotek/limits.h"

#include <charconv>
#include <cmath>
#include <fstream>

#include "topotek/codec.h"

namespace topotek {
namespace {

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

// from_chars không phụ thuộc locale và không chấp nhận rác ở cuối.
bool parseAngle(const std::string& text, double& out) {
    const char* end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, out);
    return result.ec == std::errc() && result.ptr == end && std::isfinite(out) &&
           out >= kMinEncodableAngle && out <= kMaxEncodableAngle;
}

}  // namespace

std::optional<Limits> loadLimits(const std::string& path, std::string& error) {
    std::ifstream file(path);
    if (!file) {
        error = "cannot open limits file: " + path;
        return std::nullopt;
    }
    Limits limits;
    std::string line;
    for (int number = 1; std::getline(file, line); ++number) {
        line = trim(line.substr(0, line.find('#')));
        if (line.empty()) {
            continue;
        }
        const std::string where = path + ":" + std::to_string(number) + ": ";
        const auto equals = line.find('=');
        if (equals == std::string::npos) {
            error = where + "expected key=value";
            return std::nullopt;
        }
        const std::string key = trim(line.substr(0, equals));
        double* target = key == "yaw_min"     ? &limits.yawMin
                         : key == "yaw_max"   ? &limits.yawMax
                         : key == "pitch_min" ? &limits.pitchMin
                         : key == "pitch_max" ? &limits.pitchMax
                                              : nullptr;
        if (target == nullptr) {
            error = where + "unknown key '" + key + "'";
            return std::nullopt;
        }
        if (!parseAngle(trim(line.substr(equals + 1)), *target)) {
            error = where + "invalid angle";
            return std::nullopt;
        }
    }
    if (file.bad()) {
        error = "error while reading limits file: " + path;
        return std::nullopt;
    }
    if (limits.yawMin >= limits.yawMax || limits.pitchMin >= limits.pitchMax) {
        error = path + ": minimum must be below maximum";
        return std::nullopt;
    }
    return limits;
}

}  // namespace topotek
