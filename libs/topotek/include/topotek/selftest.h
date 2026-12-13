// Tự kiểm không cần thiết bị: vector mẫu của tài liệu và gói ghi từ máy thật (theo thư viện Python).
#pragma once

#include <string>
#include <vector>

namespace topotek {

struct SelfTestCase {
    std::string name;
    bool passed = false;
};

std::vector<SelfTestCase> runSelfTest();

}  // namespace topotek
