#include "output.h"

#include <charconv>
#include <cmath>

namespace cli {
namespace {

constexpr const char* kHex = "0123456789ABCDEF";

// Không dùng iostream/printf để số không phụ thuộc locale.
std::string formatNumber(double value) {
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    std::string text(buffer, result.ptr);
    if (std::isfinite(value) && text.find_first_of(".e") == std::string::npos) {
        text += ".0";  // giữ kiểu số thực như Python: 10.0
    }
    return text;
}

}  // namespace

std::string jsonQuote(std::string_view text) {
    std::string out = "\"";
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\r') {
            out += "\\r";
        } else if (c == '\t') {
            out += "\\t";
        } else if (byte < 0x20 || byte >= 0x7F) {
            // Dữ liệu từ thiết bị có thể không phải UTF-8: thoát từng byte để JSON luôn hợp lệ.
            out += "\\u00";
            out += kHex[byte >> 4];
            out += kHex[byte & 0xF];
        } else {
            out += c;
        }
    }
    return out + "\"";
}

std::string printablePacket(std::string_view bytes) {
    std::string out;
    for (const char c : bytes) {
        const auto byte = static_cast<unsigned char>(c);
        if (c == '\\') {
            out += "\\\\";
        } else if (byte >= 0x20 && byte <= 0x7E) {
            out += c;
        } else {
            out += "\\x";
            out += kHex[byte >> 4];
            out += kHex[byte & 0xF];
        }
    }
    return out;
}

std::string hexBytes(std::string_view bytes) {
    std::string out;
    for (const char c : bytes) {
        const auto byte = static_cast<unsigned char>(c);
        out += kHex[byte >> 4];
        out += kHex[byte & 0xF];
    }
    return out;
}

Value Value::array(std::vector<Value> items) {
    Value value;
    value.kind_ = Kind::Array;
    value.items_ = std::move(items);
    return value;
}

Value Value::object() {
    Value value;
    value.kind_ = Kind::Object;
    return value;
}

Value& Value::add(std::string key, Value value) {
    keys_.push_back(std::move(key));
    items_.push_back(std::move(value));
    return *this;
}

std::string Value::json() const {
    if (kind_ != Kind::Scalar) {
        const bool isObject = kind_ == Kind::Object;
        std::string out = isObject ? "{" : "[";
        for (std::size_t i = 0; i < items_.size(); ++i) {
            out += i ? ", " : "";
            out += isObject ? jsonQuote(keys_[i]) + ": " : "";
            out += items_[i].json();
        }
        return out + (isObject ? "}" : "]");
    }
    if (const auto* flag = std::get_if<bool>(&data_)) {
        return *flag ? "true" : "false";
    }
    if (const auto* integer = std::get_if<long long>(&data_)) {
        return std::to_string(*integer);
    }
    if (const auto* number = std::get_if<double>(&data_)) {
        return std::isfinite(*number) ? formatNumber(*number) : "null";
    }
    if (const auto* string = std::get_if<std::string>(&data_)) {
        return jsonQuote(*string);
    }
    return "null";
}

std::string Value::nested() const {
    if (kind_ != Kind::Scalar) {
        const bool isObject = kind_ == Kind::Object;
        std::string out = isObject ? "{" : "[";
        for (std::size_t i = 0; i < items_.size(); ++i) {
            out += i ? ", " : "";
            out += isObject ? "'" + keys_[i] + "': " : "";
            out += items_[i].nested();
        }
        return out + (isObject ? "}" : "]");
    }
    if (const auto* string = std::get_if<std::string>(&data_)) {
        return "'" + printablePacket(*string) + "'";
    }
    return text();
}

std::string Value::text() const {
    if (kind_ == Kind::Object) {
        std::string out;
        for (std::size_t i = 0; i < items_.size(); ++i) {
            const bool isString = std::holds_alternative<std::string>(items_[i].data_);
            out += (i ? " " : "") + keys_[i] + "=" +
                   (isString ? items_[i].text() : items_[i].nested());
        }
        return out;
    }
    if (kind_ == Kind::Array) {
        return nested();
    }
    if (const auto* flag = std::get_if<bool>(&data_)) {
        return *flag ? "True" : "False";
    }
    if (const auto* integer = std::get_if<long long>(&data_)) {
        return std::to_string(*integer);
    }
    if (const auto* number = std::get_if<double>(&data_)) {
        return formatNumber(*number);
    }
    if (const auto* string = std::get_if<std::string>(&data_)) {
        return printablePacket(*string);  // không để byte điều khiển từ thiết bị ra terminal
    }
    return "None";
}

}  // namespace cli
