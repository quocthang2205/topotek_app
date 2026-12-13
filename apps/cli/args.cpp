#include "args.h"

#include <cctype>
#include <charconv>
#include <cmath>
#include <stdexcept>

namespace cli {
namespace {

// Cờ chung được đặt trước hoặc sau tên lệnh.
const std::vector<OptionSpec> kGlobalOptions = {
    {"--ip", true},     {"--port", true}, {"--local-port", true}, {"--serial", true},
    {"--log", true},    {"--dry-run"},    {"--json"},             {"--verbose"},
    {"--force"},        {"--help"}};

// "-30" và "-.5" là số âm, không phải tùy chọn.
bool looksLikeOption(const std::string& token) {
    return token.size() > 1 && token[0] == '-' &&
           !std::isdigit(static_cast<unsigned char>(token[1])) && token[1] != '.';
}

const OptionSpec* find(const std::vector<OptionSpec>& specs, const std::string& name) {
    for (const auto& spec : specs) {
        if (spec.name == name) {
            return &spec;
        }
    }
    return nullptr;
}

[[noreturn]] void bad(const std::string& message) {
    throw std::invalid_argument(message);
}

}  // namespace

std::optional<std::string> Args::option(const std::string& name) const {
    const auto found = options.find(name);
    return found == options.end() ? std::nullopt : std::optional<std::string>(found->second);
}

std::string Args::text(std::size_t index, const std::string& fallback) const {
    return index < positional.size() ? positional[index] : fallback;
}

Args parseArguments(const std::vector<std::string>& tokens, CommandOptions commandOptions) {
    Args args;
    std::vector<OptionSpec> own;
    bool optionsEnded = false;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        std::string token = tokens[i];
        if (!optionsEnded && token == "--") {
            optionsEnded = true;
            continue;
        }
        if (optionsEnded || !looksLikeOption(token)) {
            if (args.command.empty()) {
                args.command = token;
                own = commandOptions(token);
            } else {
                args.positional.push_back(token);
            }
            continue;
        }
        if (token == "-v") {
            token = "--verbose";
        } else if (token == "-h") {
            token = "--help";
        }
        const auto equals = token.find('=');
        const std::string name = token.substr(0, equals);
        const OptionSpec* spec = find(kGlobalOptions, name);
        if (!spec) {
            spec = find(own, name);
        }
        if (!spec) {
            bad("unknown option: " + name);
        }
        std::string value;
        if (equals != std::string::npos) {
            if (!spec->takesValue) {
                bad(name + " takes no value");
            }
            value = token.substr(equals + 1);
        } else if (spec->takesValue) {
            if (++i >= tokens.size()) {
                bad(name + " needs a value");
            }
            value = tokens[i];
        }
        args.options[name] = value;
    }
    return args;
}

double parseNumber(const std::string& text, const std::string& name) {
    const char* begin = text.data();
    const char* end = begin + text.size();
    if (text.size() > 1 && text[0] == '+' && text[1] != '-') {
        ++begin;
    }
    double value = 0;
    const auto result = std::from_chars(begin, end, value);
    // from_chars nhận cả "nan", "inf": không có lệnh nào dùng được các giá trị đó.
    if (result.ec != std::errc() || result.ptr != end || !std::isfinite(value)) {
        bad(name + ": not a number: '" + text + "'");
    }
    return value;
}

int parseInteger(const std::string& text, const std::string& name, int base) {
    const char* begin = text.data();
    const char* end = begin + text.size();
    if (text.size() > 1 && text[0] == '+' && text[1] != '-') {
        ++begin;
    }
    int value = 0;
    const auto result = std::from_chars(begin, end, value, base);
    if (result.ec != std::errc() || result.ptr != end) {
        bad(name + ": not an integer: '" + text + "'");
    }
    return value;
}

int parseRange(const std::string& text, const std::string& name, int low, int high) {
    const int value = parseInteger(text, name);
    if (value < low || value > high) {
        bad(name + " must be " + std::to_string(low) + ".." + std::to_string(high));
    }
    return value;
}

double parseSeconds(const std::string& text, const std::string& name, double highest) {
    const double value = parseNumber(text, name);
    if (value < 0 || value > highest) {
        bad(name + " must be 0.." + std::to_string(static_cast<int>(highest)) + " seconds");
    }
    return value;
}

std::size_t parseChoice(const std::string& value, const std::string& name,
                        const std::vector<std::string>& choices) {
    std::string listed;
    for (std::size_t i = 0; i < choices.size(); ++i) {
        if (choices[i] == value) {
            return i;
        }
        listed += (i ? ", " : "") + choices[i];
    }
    bad(name + " must be one of: " + listed);
}

}  // namespace cli
