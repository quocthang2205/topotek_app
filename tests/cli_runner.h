// Chạy topotek-cli như tiến trình con. Luôn ép địa chỉ 127.0.0.1 để test không chạm thiết bị.
#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

#include "fake_gimbal.h"
#include "topotek/packet.h"
#include "wait_until.h"

namespace test {

struct CliResult {
    int code = -1;  // âm: bị tín hiệu giết
    std::string out;
    std::string err;
};

// Socket UDP chỉ để giữ một cổng loopback (thiết bị câm, hoặc cổng đang bận).
class BoundPort {
public:
    BoundPort() : fd_(::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0)) {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t length = sizeof(address);
        if (::bind(fd_, reinterpret_cast<sockaddr*>(&address), length) != 0 ||
            ::getsockname(fd_, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
            throw std::runtime_error("cannot bind loopback");
        }
        port_ = ntohs(address.sin_port);
    }
    ~BoundPort() { ::close(fd_); }
    std::uint16_t port() const { return port_; }
    int fd() const { return fd_; }

private:
    int fd_;
    std::uint16_t port_ = 0;
};

class CliProcess {
public:
    // `stdoutFd`, `stderrFd` >= 0 thay file tạm làm stdout, stderr.
    CliProcess(const std::vector<std::string>& args, std::uint16_t port, int stdoutFd = -1, int stderrFd = -1)
        : out_(std::tmpfile()), err_(std::tmpfile()) {
        const std::string portText = std::to_string(port);
        std::vector<std::string> all = {TOPOTEK_CLI_PATH};
        all.insert(all.end(), args.begin(), args.end());
        std::vector<char*> argv;
        for (auto& arg : all) {
            argv.push_back(arg.data());
        }
        argv.push_back(nullptr);
        // Đặt trước fork: setenv trong tiến trình con của chương trình đa luồng không an toàn.
        ::setenv("KHT_IP", "127.0.0.1", 1);
        ::setenv("KHT_PORT", portText.c_str(), 1);
        pid_ = ::fork();
        if (pid_ == 0) {
            ::dup2(stdoutFd >= 0 ? stdoutFd : ::fileno(out_), 1);
            ::dup2(stderrFd >= 0 ? stderrFd : ::fileno(err_), 2);
            ::execv(argv[0], argv.data());
            ::_exit(127);
        }
    }
    ~CliProcess() {
        if (pid_ > 0) {
            ::kill(pid_, SIGKILL);
            ::waitpid(pid_, nullptr, 0);
        }
        std::fclose(out_);
        std::fclose(err_);
    }
    CliProcess(const CliProcess&) = delete;
    CliProcess& operator=(const CliProcess&) = delete;

    void signal(int number) const { ::kill(pid_, number); }

    CliResult wait(std::chrono::milliseconds limit = std::chrono::seconds(30)) {
        CliResult result;
        int status = 0;
        if (waitUntil([&] { return ::waitpid(pid_, &status, WNOHANG) == pid_; }, limit)) {
            pid_ = -1;
            result.code = WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
        }
        result.out = contents(out_);
        result.err = contents(err_);
        return result;
    }

private:
    static std::string contents(std::FILE* file) {
        std::rewind(file);
        std::string text;
        char buffer[4096];
        std::size_t count = 0;
        while ((count = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
            text.append(buffer, count);
        }
        return text;
    }

    std::FILE* out_;
    std::FILE* err_;
    pid_t pid_ = -1;
};

// Fake gimbal cùng các tiện ích chạy CLI trỏ vào nó.
struct CliRig {
    topotek::fake::FakeGimbal fake;

    explicit CliRig(topotek::fake::Options options = {}) : fake(options) {
        std::string error;
        if (!fake.start(error)) {
            throw std::runtime_error(error);
        }
    }

    std::vector<std::string> args(const std::vector<std::string>& command) const {
        std::vector<std::string> all = {"--ip", "127.0.0.1", "--port", std::to_string(fake.port()),
                                        "--local-port", "0"};
        all.insert(all.end(), command.begin(), command.end());
        return all;
    }

    CliResult run(const std::vector<std::string>& command) const {
        CliProcess process(args(command), fake.port());
        return process.wait();
    }

    // Số gói đã nhận có ID và data cho trước (data rỗng: mọi data).
    int count(const std::string& id, const std::string& data = "") const {
        int total = 0;
        for (const auto& bytes : fake.received()) {
            const auto frame = topotek::parseFrame(bytes);
            total += frame && frame->id == id && (data.empty() || frame->data == data) ? 1 : 0;
        }
        return total;
    }

    bool waitFor(const std::string& id, const std::string& data = "", int atLeast = 1) const {
        return waitUntil([&] { return count(id, data) >= atLeast; });
    }
};

}  // namespace test
