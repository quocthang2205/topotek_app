// Giá trị kết quả và hai cách in: JSON (--json) và "k=v" như bản Python.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace cli {

class Value {
public:
    Value() = default;  // null
    Value(bool value) : data_(value) {}
    Value(int value) : data_(static_cast<long long>(value)) {}
    Value(long long value) : data_(value) {}
    Value(double value) : data_(value) {}
    Value(const char* value) : data_(std::string(value)) {}
    Value(std::string value) : data_(std::move(value)) {}
    template <typename T>
    Value(const std::optional<T>& value) {
        if (value) {
            *this = Value(*value);
        }
    }

    static Value array(std::vector<Value> items);
    static Value object();
    Value& add(std::string key, Value value);  // chỉ dùng cho object

    std::string json() const;
    // Cấp ngoài cùng là "k=v k=v"; giá trị lồng nhau in kiểu dict của Python.
    std::string text() const;

private:
    enum class Kind { Scalar, Array, Object };
    std::string nested() const;

    Kind kind_ = Kind::Scalar;
    std::variant<std::monostate, bool, long long, double, std::string> data_;
    std::vector<std::string> keys_;
    std::vector<Value> items_;
};

std::string jsonQuote(std::string_view text);

// Byte không in được thành \xNN (gói GPS, UAV là nhị phân), '\' thành "\\".
std::string printablePacket(std::string_view bytes);
std::string hexBytes(std::string_view bytes);

}  // namespace cli
