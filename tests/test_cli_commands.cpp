// Cả 47 lệnh: chạy với fake gimbal, và --dry-run (so byte, không gửi gì).
#include <set>
#include <sstream>

#include "cli_cases.h"
#include "cli_runner.h"
#include "output.h"
#include "test_support.h"

namespace {

using test::CliRig;

std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream stream(text);
    for (std::string line; std::getline(stream, line);) {
        out.push_back(line);
    }
    return out;
}

// So từng gói ở dạng in được; "abc*" khớp tiền tố (gói chứa giờ hiện tại).
void checkPackets(const std::string& command, const std::vector<std::string>& actual,
                  const std::vector<std::string>& expected) {
    bool same = actual.size() == expected.size();
    for (std::size_t i = 0; same && i < actual.size(); ++i) {
        const std::string& want = expected[i];
        same = !want.empty() && want.back() == '*'
                   ? actual[i].compare(0, want.size() - 1, want, 0, want.size() - 1) == 0
                   : actual[i] == cli::printablePacket(want);
    }
    if (!same) {
        test::fail(__FILE__, __LINE__,
                   command + ": packets " + test::show(actual) + ", expected " + test::show(expected));
    }
}

// Fake chỉ tự phát tới địa chỉ đã từng gửi cho nó; gửi một gói rác trước để temps nhận được.
std::uint16_t primePeer(std::uint16_t fakePort) {
    test::BoundPort socket;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(fakePort);
    ::sendto(socket.fd(), "x", 1, 0, reinterpret_cast<const sockaddr*>(&address), sizeof(address));
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return socket.port();
}

TEST_CASE(tableCoversExactlyTheListedCommands) {
    CliRig rig;
    const auto help = rig.run({"--help"});
    std::set<std::string> listed;
    for (const auto& line : lines(help.out)) {
        if (line.rfind("  ", 0) == 0 && line.size() > 2 && line[2] != ' ') {
            std::istringstream words(line);
            std::string name;
            words >> name;
            listed.insert(name);
        }
    }
    std::set<std::string> covered;
    for (const auto& testCase : test::cliCases()) {
        covered.insert(testCase.args.front());
    }
    CHECK_EQ(listed.size(), std::size_t{47});
    CHECK(listed == covered);
}

TEST_CASE(everyCommandRunsAgainstTheFake) {
    for (const auto& testCase : test::cliCases()) {
        const std::string name = testCase.args.front();
        topotek::fake::Options options;
        options.thermalPush = name == "temps";
        CliRig rig(options);
        auto args = rig.args(testCase.args);
        if (name == "temps") {
            args[5] = std::to_string(primePeer(rig.fake.port()));  // giá trị của --local-port
        }
        const std::size_t before = rig.fake.received().size();
        test::CliProcess process(args, rig.fake.port());
        const auto result = process.wait();
        if (result.code != 0) {
            test::fail(__FILE__, __LINE__, name + ": exit " + std::to_string(result.code) + " " +
                                               result.out + result.err);
        }
        const auto& expected = testCase.real.empty() ? testCase.dry : testCase.real;
        test::waitUntil([&] { return rig.fake.received().size() >= before + expected.size(); });
        std::this_thread::sleep_for(std::chrono::milliseconds(30));  // bắt cả gói thừa
        std::vector<std::string> actual;
        const auto received = rig.fake.received();
        for (std::size_t i = before; i < received.size(); ++i) {
            actual.push_back(cli::printablePacket(received[i]));
        }
        checkPackets(name, actual, expected);
    }
}

TEST_CASE(dryRunPrintsThePacketsAndSendsNothing) {
    CliRig rig;
    test::BoundPort busy;  // nếu dry-run mở socket ở cổng này thì lệnh sẽ lỗi
    for (const auto& testCase : test::cliCases()) {
        const std::string name = testCase.args.front();
        auto args = rig.args(testCase.args);
        args[5] = std::to_string(busy.port());
        args.insert(args.begin(), "--dry-run");
        test::CliProcess process(args, rig.fake.port());
        const auto result = process.wait();
        if (result.code != 0) {
            test::fail(__FILE__, __LINE__, name + ": exit " + std::to_string(result.code) + " " +
                                               result.err);
        }
        if (name != "selftest") {
            checkPackets(name + " (dry-run)", lines(result.out), testCase.dry);
        }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK_EQ(rig.fake.received().size(), std::size_t{0});
}

}  // namespace
