#include <exception>

#include "test_support.h"

namespace test {
namespace {
int failures = 0;
}

std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

void fail(const char* file, int line, const std::string& message) {
    ++failures;
    std::cerr << file << ":" << line << ": " << message << "\n";
}

}  // namespace test

// Đối số tùy chọn: chỉ chạy các case có tên chứa chuỗi đó.
int main(int argc, char** argv) {
    const std::string filter = argc > 1 ? argv[1] : "";
    int ran = 0;
    int failed = 0;
    for (const auto& testCase : test::registry()) {
        if (std::string(testCase.name).find(filter) == std::string::npos) {
            continue;
        }
        const int before = test::failures;
        try {
            testCase.run();
        } catch (const std::exception& error) {
            test::fail(testCase.name, 0, std::string("exception: ") + error.what());
        }
        ++ran;
        if (test::failures != before) {
            ++failed;
            std::cerr << "FAILED " << testCase.name << "\n";
        }
    }
    std::cout << ran << " cases, " << failed << " failed\n";
    return failed == 0 && ran > 0 ? 0 : 1;
}
