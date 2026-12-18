// Thẻ nhớ, giờ, đọc ID, lệnh thô và tự kiểm.
#include <iostream>
#include <stdexcept>

#include "context.h"
#include "topotek/selftest.h"

namespace cli {
namespace {

Value sdValue(const topotek::SdInfo& sd) {
    Value value = Value::object();
    return value.add("card_present", sd.cardPresent).add("free_mb", sd.freeMb).add("total_mb", sd.totalMb);
}

int sd(const Context& context) {
    const auto info = context.gimbal.sdInfo(context.wait(topotek::Millis(1500)));
    context.print(sdValue(info));
    return info.freeMb && info.totalMb ? kOk : kFailed;
}

int syncTime(const Context& context) {
    return sentCode(context.args.flag("--beijing") ? context.gimbal.syncTimeLocal()
                                                   : context.gimbal.syncTimeUtc());
}

int info(const Context& context) {
    const auto result = context.gimbal.info(context.wait(topotek::Millis(800)));
    Value value = Value::object();
    bool answered = result.sd.freeMb || result.sd.totalMb;
    for (const auto& [key, data] : result.entries) {
        value.add(key, data);
        answered = answered || data.has_value();
    }
    context.print(value.add("sd", sdValue(result.sd)));
    // Model có thể không hỗ trợ vài mục; chỉ coi là lỗi khi không mục nào trả lời.
    return answered ? kOk : kFailed;
}

int read(const Context& context) {
    const std::string dst = context.args.text(0);
    parseChoice(dst, "dst", {"M", "D", "E", "G"});
    const auto data = context.gimbal.read(dst[0], context.args.text(1), context.args.text(2, "00"),
                                          context.wait(topotek::Millis(1200)));
    Value value = Value::object();
    context.print(value.add("data", data));
    return data ? kOk : kFailed;
}

int raw(const Context& context) {
    return sentCode(context.gimbal.raw(context.args.text(0)));
}

// Không dùng gimbal: main() gọi trước khi mở transport.
int selfTest(const Context& context) {
    bool passed = true;
    std::vector<Value> cases;
    for (const auto& result : topotek::runSelfTest()) {
        passed = passed && result.passed;
        if (context.json) {
            Value item = Value::object();
            cases.push_back(item.add("name", result.name).add("passed", result.passed));
        } else {
            std::cout << (result.passed ? "OK    " : "FAIL  ") << result.name << "\n";
        }
    }
    if (context.json) {
        Value value = Value::object();
        std::cout << value.add("passed", passed).add("cases", Value::array(cases)).json() << "\n";
    } else {
        std::cout << (passed ? "ALL PASSED" : "FAILED") << "\n";
    }
    return passed ? kOk : kFailed;
}

}  // namespace

std::vector<Command> systemCommands() {
    return {
        {"sd", "", 0, 0, {}, sd},
        {"synctime", "[--beijing]", 0, 0, {{"--beijing"}}, syncTime},
        {"info", "", 0, 0, {}, info},
        {"read", "M|D|E|G <ID> [data=00]", 2, 3, {}, read},
        {"raw", "<text after #TPP (#TPU with --serial)>", 1, 1, {}, raw},
        {"selftest", "", 0, 0, {}, selfTest, false},
    };
}

}  // namespace cli
