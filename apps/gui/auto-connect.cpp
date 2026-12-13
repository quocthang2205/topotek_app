#include "auto-connect.h"

#include <memory>

namespace {

constexpr int kHeartbeatMs = 2000;  // dưới ngưỡng đổi màu chấm trạng thái của thanh trên
constexpr int kRetryTicks = 5;      // mở liên kết lỗi thì 10 s thử lại, để không tràn thông báo

struct State {
    bool waiting = false;  // đang chờ mở được liên kết; bấm "Ngắt" sau đó thì không tự mở lại
    int ticks = 0;
};

}  // namespace

QTimer* installAutoConnect(QAbstractButton* toggle, GimbalController* controller, QAbstractButton* connectButton,
                           std::function<void()> startVideo) {
    auto* timer = new QTimer(toggle);
    timer->setInterval(kHeartbeatMs);
    auto state = std::make_shared<State>();
    const auto ask = [controller] {
        // Đọc tên mẫu (PA2): không làm gimbal chuyển động hay đổi cài đặt.
        controller->send("hỏi trạng thái", [](topotek::Gimbal& g) { return g.raw("G2rPA200"); }, true);
    };
    const auto open = [controller, connectButton, state, ask] {
        connectButton->click();
        if (controller->isConnected()) {
            state->waiting = false;
            ask();
        }
    };
    QObject::connect(timer, &QTimer::timeout, toggle, [controller, state, ask, open] {
        if (controller->isConnected()) {
            state->waiting = false;
            ask();
        } else if (state->waiting && ++state->ticks % kRetryTicks == 0) {
            open();
        }
    });
    QObject::connect(toggle, &QAbstractButton::toggled, toggle,
                     [timer, controller, state, ask, open, startVideo = std::move(startVideo)](bool on) {
                         if (!on) {
                             timer->stop();
                             state->waiting = false;
                             return;
                         }
                         state->waiting = true;
                         state->ticks = 0;
                         if (controller->isConnected()) {
                             ask();
                         } else {
                             open();
                         }
                         startVideo();
                         timer->start();
                     });
    return timer;
}
