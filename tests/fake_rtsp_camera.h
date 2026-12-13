// Máy chủ RTSP giả trên 127.0.0.1, trả lời DESCRIBE giống camera: Content-Base không có "/" ở cuối.
#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

namespace test {

class FakeRtspCamera {
public:
    FakeRtspCamera() : listener_(::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0)) {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t length = sizeof(address);
        if (::bind(listener_, reinterpret_cast<sockaddr*>(&address), length) == 0 && ::listen(listener_, 4) == 0 &&
            ::getsockname(listener_, reinterpret_cast<sockaddr*>(&address), &length) == 0) {
            port_ = ntohs(address.sin_port);
            thread_ = std::thread([this] { serve(); });
        }
    }
    ~FakeRtspCamera() {
        stopping_ = true;
        if (thread_.joinable()) {
            thread_.join();
        }
        ::close(listener_);
    }
    FakeRtspCamera(const FakeRtspCamera&) = delete;
    FakeRtspCamera& operator=(const FakeRtspCamera&) = delete;

    int port() const { return port_; }
    std::string setupUrl() const {  // rỗng: chưa nhận SETUP
        std::lock_guard<std::mutex> lock(mutex_);
        return setupUrl_;
    }

private:
    bool readable(int fd) const {
        pollfd descriptor{fd, POLLIN, 0};
        while (!stopping_) {
            if (::poll(&descriptor, 1, 20) > 0) {
                return true;
            }
        }
        return false;
    }

    void serve() {
        while (readable(listener_)) {
            const int client = ::accept4(listener_, nullptr, nullptr, SOCK_CLOEXEC);
            std::string pending;
            char chunk[2048];
            while (client >= 0 && readable(client)) {
                const auto count = ::recv(client, chunk, sizeof(chunk), 0);
                if (count <= 0) {
                    break;
                }
                pending.append(chunk, static_cast<std::size_t>(count));
                for (auto end = pending.find("\r\n\r\n"); end != std::string::npos; end = pending.find("\r\n\r\n")) {
                    answer(client, pending.substr(0, end + 2));
                    pending.erase(0, end + 4);
                }
            }
            ::close(client);
        }
    }

    void answer(int client, const std::string& request) {
        std::istringstream words(request);
        std::string method, url;
        words >> method >> url;
        const auto at = request.find("CSeq:");
        const std::string cseq = at == std::string::npos ? "" : request.substr(at, request.find("\r\n", at) - at + 2);
        std::string status = "200 OK", headers, body;
        if (method == "OPTIONS") {
            headers = "Public: OPTIONS, DESCRIBE, SETUP, PLAY, TEARDOWN\r\n";
        } else if (method == "DESCRIBE") {
            body = "v=0\r\no=- 0 0 IN IP4 127.0.0.1\r\ns=fake\r\nt=0 0\r\nm=video 0 RTP/AVP 96\r\n"
                   "c=IN IP4 0.0.0.0\r\na=rtpmap:96 H264/90000\r\na=control:realvideo\r\n";
            headers = "Content-Base: " + url + "\r\nContent-Type: application/sdp\r\nContent-Length: " +
                      std::to_string(body.size()) + "\r\n";
        } else if (method == "SETUP") {
            std::lock_guard<std::mutex> lock(mutex_);
            setupUrl_ = url;
            status = "461 Unsupported Transport";  // chỉ cần biết địa chỉ, không phát hình
        }
        const std::string reply = "RTSP/1.0 " + status + "\r\n" + cseq + headers + "\r\n" + body;
        ::send(client, reply.data(), reply.size(), MSG_NOSIGNAL);
    }

    const int listener_;
    int port_ = 0;
    std::atomic<bool> stopping_{false};
    mutable std::mutex mutex_;  // setupUrl_
    std::string setupUrl_;
    std::thread thread_;
};

}  // namespace test
