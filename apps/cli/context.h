// Những gì một lệnh con nhận được, và bảng mô tả lệnh.
#pragma once

#include <string>
#include <vector>

#include "args.h"
#include "interrupt.h"
#include "output.h"
#include "topotek/gimbal.h"

namespace cli {

constexpr int kOk = 0;
constexpr int kFailed = 1;  // không gửi được hoặc không có phản hồi
constexpr int kUsage = 2;   // tham số sai

// Một mục đọc lại sau lệnh ghi.
struct Query {
    const char* key;
    char dst;
    const char* id;
    bool position = false;  // dữ liệu là s16 dạng 4 hex
};

struct Context {
    const Args& args;
    topotek::Gimbal& gimbal;
    Interrupt& interrupt;
    bool json = false;
    bool dryRun = false;
    bool force = false;

    void print(const Value& value) const;      // bỏ qua khi dry-run: không có kết quả đo nào
    void printJson(const Value& value) const;  // dòng JSON bất kể --json (watch, bench)
    topotek::Millis wait(topotek::Millis real) const;  // dry-run không chờ phản hồi
    void sleep(double seconds) const;                  // cắt ngay khi bị Ctrl+C
    // Đọc lại giá trị sau lệnh ghi và in ra; kFailed nếu có mục không trả lời.
    int readBack(const std::vector<Query>& queries) const;
};

struct Command {
    const char* name;
    const char* usage;  // phần tham số, dùng cho --help
    std::size_t minArgs;
    std::size_t maxArgs;
    std::vector<OptionSpec> options;
    int (*run)(const Context&);
    bool needsDevice = true;
};

std::vector<Command> motionCommands();
std::vector<Command> attitudeCommands();
std::vector<Command> lensCommands();
std::vector<Command> imageCommands();
std::vector<Command> sensorCommands();
std::vector<Command> systemCommands();

inline int sentCode(bool sent) { return sent ? kOk : kFailed; }

}  // namespace cli
