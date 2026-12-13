#include "context.h"

#include <iostream>

namespace cli {
namespace {

// Chờ bản echo của lệnh ghi (cùng ID) đi qua trước khi hỏi, để không nhận echo làm giá trị đọc lại.
constexpr double kEchoSettleSeconds = 0.2;
constexpr topotek::Millis kReadBackTimeout{1200};

}  // namespace

void Context::print(const Value& value) const {
    if (!dryRun) {
        std::cout << (json ? value.json() : value.text()) << std::endl;
    }
}

void Context::printJson(const Value& value) const {
    if (!dryRun) {
        std::cout << value.json() << std::endl;
    }
}

topotek::Millis Context::wait(topotek::Millis real) const {
    return dryRun ? topotek::Millis(0) : real;
}

void Context::sleep(double seconds) const {
    if (!dryRun) {
        interrupt.sleepFor(seconds);
    }
}

int Context::readBack(const std::vector<Query>& queries) const {
    sleep(kEchoSettleSeconds);
    Value result = Value::object();
    int code = kOk;
    for (const Query& query : queries) {
        const auto data = gimbal.read(query.dst, query.id, "00", wait(kReadBackTimeout));
        if (!data) {
            code = kFailed;
        }
        if (data && query.position && data->size() >= 4) {
            result.add(query.key, topotek::decodeS16(std::string_view(*data).substr(0, 4)));
        } else {
            result.add(query.key, data);
        }
    }
    print(result);
    if (code != kOk && !dryRun) {
        std::cerr << "error: command sent but no reply to the read-back\n";
    }
    return code;
}

}  // namespace cli
