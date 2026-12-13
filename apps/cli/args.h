// Bộ phân tích tham số theo bảng. Mọi giá trị từ dòng lệnh được kiểm tại đây, trước khi gửi.
// Lỗi ném std::invalid_argument.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace cli {

struct OptionSpec {
    std::string name;  // gồm cả "--"
    bool takesValue = false;
};

struct Args {
    std::string command;
    std::vector<std::string> positional;
    std::map<std::string, std::string> options;  // cờ không giá trị lưu chuỗi rỗng

    bool flag(const std::string& name) const { return options.count(name) != 0; }
    std::optional<std::string> option(const std::string& name) const;
    std::string text(std::size_t index, const std::string& fallback = "") const;
};

// commandOptions trả các tùy chọn riêng của một lệnh; ném lỗi nếu không có lệnh đó.
using CommandOptions = std::vector<OptionSpec> (*)(const std::string& command);
Args parseArguments(const std::vector<std::string>& tokens, CommandOptions commandOptions);

double parseNumber(const std::string& text, const std::string& name);
int parseInteger(const std::string& text, const std::string& name, int base = 10);
int parseRange(const std::string& text, const std::string& name, int low, int high);
double parseSeconds(const std::string& text, const std::string& name, double highest = 3600);

// Trả chỉ số của `value` trong danh sách lựa chọn.
std::size_t parseChoice(const std::string& value, const std::string& name,
                        const std::vector<std::string>& choices);

}  // namespace cli
