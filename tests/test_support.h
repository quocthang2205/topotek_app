// Khung test tối giản: không thêm thư viện ngoài.
#pragma once

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace test {

struct Case {
    const char* name;
    void (*run)();
};

std::vector<Case>& registry();
void fail(const char* file, int line, const std::string& message);

struct Registrar {
    Registrar(const char* name, void (*run)()) { registry().push_back({name, run}); }
};

// Gói có byte nhị phân nên in ký tự lạ dạng \xNN.
inline std::string printable(const std::string& text) {
    static const char* const kDigits = "0123456789ABCDEF";
    std::string out;
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte >= 0x20 && byte <= 0x7E) {
            out += c;
        } else {
            out += "\\x";
            out += kDigits[byte >> 4];
            out += kDigits[byte & 0xF];
        }
    }
    return out;
}

inline std::string show(const std::string& value) { return "\"" + printable(value) + "\""; }
inline std::string show(const std::vector<std::string>& values) {
    std::string out = "[";
    for (const auto& value : values) {
        out += " " + show(value);
    }
    return out + " ]";
}
template <typename T>
std::string show(const T& value) {
    std::ostringstream out;
    out << value;
    return out.str();
}

}  // namespace test

#define TEST_CASE(name)                                        \
    static void name();                                        \
    static const test::Registrar name##Registrar(#name, name); \
    static void name()

#define CHECK(condition)                                  \
    do {                                                  \
        if (!(condition)) {                               \
            test::fail(__FILE__, __LINE__, #condition);   \
        }                                                 \
    } while (false)

#define CHECK_EQ(actual, expected)                                                          \
    do {                                                                                    \
        const auto& actualValue = (actual);                                                 \
        const auto& expectedValue = (expected);                                             \
        if (!(actualValue == expectedValue)) {                                              \
            test::fail(__FILE__, __LINE__, std::string(#actual) + " = " +                   \
                       test::show(actualValue) + ", expected " + test::show(expectedValue)); \
        }                                                                                   \
    } while (false)

#define CHECK_THROWS(expression)                                        \
    do {                                                                \
        bool thrown = false;                                            \
        try {                                                           \
            (void)(expression);                                         \
        } catch (const std::invalid_argument&) {                        \
            thrown = true;                                              \
        }                                                               \
        if (!thrown) {                                                  \
            test::fail(__FILE__, __LINE__, "no throw: " #expression);   \
        }                                                               \
    } while (false)
