// Mọi lệnh của gimbal. Dùng được đồng thời từ nhiều luồng.
//
// Quy ước trả về: lệnh ghi trả false khi không gửi được (gimbal không xác nhận đã làm);
// lệnh đọc trả nullopt khi không có phản hồi hợp lệ; tham số sai ném std::invalid_argument
// trước khi gửi bất kỳ byte nào.
//
// Gọi lệnh đọc hoặc lệnh chờ (watch, gotoWait, bench, record, snap, lrf...) từ trong callback
// sẽ trả về ngay và không gửi gì.
//
// Khi đối tượng bị hủy, mọi chuyển động liên tục đã bắt đầu (rate, zoom, focus, aperture,
// dzoom giữ, LRF liên tục, luồng góc) được dừng. Hủy đối tượng chỉ khi không còn luồng nào đang gọi.
// Ctrl+C không chạy destructor: ứng dụng phải tự bắt tín hiệu.
#pragma once

#include <atomic>
#include <bitset>
#include <condition_variable>
#include <ctime>
#include <deque>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <set>
#include <thread>

#include "topotek/packet.h"
#include "topotek/transport.h"
#include "topotek/types.h"

namespace topotek {

class PacketLogQueue;

class Gimbal {
public:
    using FrameHandler = std::function<void(const Frame&)>;
    using PacketLogger = std::function<void(const RawPacket&)>;
    using SampleHandler = std::function<bool(AngleMode, const Attitude&)>;  // false: dừng sớm

    // Không gửi lệnh nào khi tạo. transport không được null.
    explicit Gimbal(std::unique_ptr<Transport> transport, GimbalOptions options = {});
    ~Gimbal();
    Gimbal(const Gimbal&) = delete;
    Gimbal& operator=(const Gimbal&) = delete;

    // Callback chạy trên luồng IO: không hủy Gimbal trong đó.
    void setFrameHandler(FrameHandler handler);
    // Logger chạy trên luồng riêng nên có chậm hay kẹt cũng không giữ chân lệnh gửi; nó không được gọi
    // lại Gimbal. setPacketLogger trả về khi logger cũ đã nhận hết gói đang chờ.
    void setPacketLogger(PacketLogger logger);
    bool flushPacketLog(Millis timeout);  // false: logger chưa nhận hết khi hết thời gian
    Telemetry telemetry() const;
    Stats stats() const;

    // Gimbal: đọc góc
    std::optional<Attitude> attitude(AngleMode mode = AngleMode::Gyro, Millis timeout = Millis(1500));
    bool stream(bool on, bool gyro = true, bool encoder = true);
    bool watch(Millis duration, const SampleHandler& onSample);  // bật luồng, đọc, rồi tắt

    // Gimbal: chuyển động
    bool stop();  // gửi 3 lần vì UDP rơi gói; hủy gotoWait/bench đang chạy
    bool jog(JogDir direction);  // chạy theo hướng tới khi stop()
    bool home();
    bool down90();
    bool yawMode(YawMode mode);
    bool calibrate();  // ứng dụng phải hỏi xác nhận: gimbal chuyển động
    bool goTo(std::optional<double> yaw, std::optional<double> pitch,
              std::optional<double> roll = std::nullopt, MoveOptions options = {});
    GotoResult gotoWait(double yaw, double pitch, const GotoWaitOptions& options = {});
    BenchSummary bench(const BenchOptions& options = {},
                       const std::function<void(const BenchRow&)>& onRow = {});
    bool rate(int yawSpeed, int pitchSpeed);  // -99..99, chạy tới khi stop()
    bool motor(bool on);
    std::uint64_t motionEpoch();  // tăng sau mỗi lệnh chuyển động hoặc stop()
    // Chỉ tăng khi có lệnh quyết định gimbal quay đi đâu: stop, rate, jog, goto, home, down90, calibrate, bám mục tiêu.
    // Đổi chế độ yaw, bật tắt motor và lệnh thô thì không: sau các lệnh đó tốc độ của rate() có thể vẫn còn hiệu lực.
    std::uint64_t steerEpoch();
    // Dùng khi ứng dụng sắp hủy Gimbal: mọi lệnh đang chờ trả về ngay, gotoWait/bench không gửi
    // thêm chuyển động. Không hoàn tác được. Lệnh ghi (kể cả stop) vẫn gửi bình thường.
    void abortWaits();

    // Bám mục tiêu bằng chức năng có sẵn của gimbal: gimbal tự xoay theo vật cho tới stopTracking() hoặc
    // stop(). x, y là 0..1 trên khung hình gimbal phát ra, gốc ở góc trên trái.
    TrackResult trackPoint(double x, double y, std::optional<std::uint64_t> expectedEpoch = std::nullopt);
    bool stopTracking();
    std::optional<TrackingState> trackingState(Millis timeout = Millis(1200));

    // Lens
    bool zoom(ZoomDir direction);
    bool focus(FocusAction action);
    bool aperture(ApertureAction action);
    // Gửi dừng zoom, focus, khẩu độ và zoom số (các camera từng được giữ), kể cả khi đã gửi dừng trước đó.
    bool stopLens();
    std::optional<int> zoomPosition();
    std::optional<int> focusPosition();
    bool setZoomFocus(std::optional<int> zoom, std::optional<int> focus);  // nullopt: giữ nguyên
    std::optional<double> magnification();
    bool setMagnification(double times);

    // Ảnh và hệ thống
    bool pip(int mode = 0x0A);      // 0..3, 0x0A: kế tiếp
    bool palette(int index = 0x0A);  // 0..0x0B
    bool day();
    bool night();
    bool rotate(int degrees);                        // 0 hoặc 180
    bool resolution(int target, int resolution);     // target 0..2, resolution 0..3
    bool codec(int stream, bool h265);
    bool bitrateKbps(int kbps);                      // 50..99999
    bool bitrateMbps(int mbps);                      // 1..8
    std::optional<std::string> readBitrate();
    bool digitalZoom(int camera, double times);      // camera 0..9, 0..99.9x
    bool digitalZoomStep(int camera, DzoomStep step);
    std::optional<DzoomInfo> readDigitalZoom();
    bool fog(FogMode mode, int intensity = 0);       // 0..255
    bool iso(int level);                             // 0 tự động, 1..5 là 100..1600
    std::optional<FileFeedback> record(RecordAction action = RecordAction::Toggle, Millis wait = Millis(2000));
    std::optional<bool> recordingState(Millis timeout = Millis(1500));
    std::optional<FileFeedback> snap(SnapKind kind = SnapKind::VisibleAndThermal, Millis wait = Millis(2000));
    SdInfo sdInfo(Millis timeout = Millis(1500));

    // Nhiệt và laser
    bool temperatureRange(bool wide);  // false: -20..150 C, true: -20..550 C
    std::optional<Thermal> temperatures(Millis wait = Millis(1500));
    // Trả 14 ký tự thô; w = h = 0 là đo một điểm.
    std::optional<std::string> temperatureRegion(int x, int y, int w = 0, int h = 0, Millis wait = Millis(1500));
    LrfResult lrf(LrfMode mode = LrfMode::Single, Millis wait = Millis(3000));

    // Định vị và thời gian
    bool feedGps(const GpsFix& fix);
    bool feedUav(const UavState& uav);
    bool feedGpsText(double lonDeg, double latDeg, double altM, double headingDeg);
    bool syncTimeUtc(std::time_t now = std::time(nullptr));    // UTC HHMMSSDDMMYY
    bool syncTimeLocal(std::time_t now = std::time(nullptr));  // TIM YYYYMMDDHHMMSS giờ máy tính

    // Tiện ích
    InfoResult info(Millis timeoutPerQuery = Millis(800));
    std::optional<std::string> read(char dst, std::string_view id, std::string_view data = "00",
                                    Millis timeout = Millis(1200));
    bool raw(std::string_view text);  // gửi "#TP" + src + text + CRC; không được theo dõi để tự dừng

private:
    struct Waiter {
        std::deque<Frame> frames;
    };
    using FrameMatcher = std::function<bool(const Frame&)>;  // true: đã đủ, ngừng chờ

    // gimbal.cpp
    bool sendPacket(const std::string& packet);
    bool sendWrite(char dst, std::string_view id, std::string_view data);
    bool sendRepeated(char dst, std::string_view id, std::string_view data);
    bool sendContinuous(bool& active, bool starts, char dst, std::string_view id, std::string_view data);
    bool sendMoving(std::string_view id, std::string_view data);  // chuyển động kéo dài, phải tự dừng
    bool sendMotion(char dst, std::string_view id, std::string_view data, bool steers = true);
    void stopActiveOutputs();
    // gimbal_io.cpp
    void ioLoop();
    bool isDuplicate(const std::string& bytes);
    void handlePacket(const std::string& bytes);
    void updateTelemetry(const Frame& frame);
    void logPacket(bool outgoing, const std::string& bytes);
    // gimbal_request.cpp
    bool onIoThread() const;  // đang ở trong callback: mọi lệnh chờ đều không được chạy
    bool exchange(const std::function<bool()>& send, Millis timeout, const FrameMatcher& onFrame);
    std::optional<Frame> request(char dst, std::string_view id, std::string_view data,
                                 const std::vector<std::string>& expect, std::size_t minLength,
                                 Millis timeout);
    // gimbal_goto_wait.cpp
    // Ném std::invalid_argument khi sai số cho phép hoặc tốc độ bù sai; trả tham số của lần bù.
    static MoveOptions checkedFineMove(const GotoWaitOptions& options);
    GotoResult gotoWaitFrom(double yaw, double pitch, const GotoWaitOptions& options,
                            std::optional<std::uint64_t> expectedEpoch, std::uint64_t& epoch);
    bool sendGotoIfUnchanged(double yaw, double pitch, const MoveOptions& move,
                             std::optional<std::uint64_t> expected, std::uint64_t& epoch, bool& failed);
    bool waitWithoutNewMotion(Millis duration, std::uint64_t epoch);
    bool motionUnchanged(std::uint64_t epoch);
    // gimbal_motion.cpp
    std::vector<std::string> gotoPackets(std::optional<double> yaw, std::optional<double> pitch,
                                         std::optional<double> roll, const MoveOptions& options) const;

    const std::unique_ptr<Transport> transport_;
    const GimbalOptions options_;

    // Thứ tự khóa: handlerMutex_ -> motionMutex_ -> sendMutex_ -> waitMutex_.
    std::recursive_mutex handlerMutex_;
    FrameHandler handler_;
    std::mutex motionMutex_;  // giữ cờ chuyển động khớp với thứ tự gói gửi đi
    std::condition_variable motionChanged_;
    std::uint64_t motionEpoch_ = 0;
    std::uint64_t steerEpoch_ = 0;
    bool rateActive_ = false;
    bool trackingActive_ = false;
    bool zoomActive_ = false;
    bool focusActive_ = false;
    bool apertureActive_ = false;
    bool lrfActive_ = false;
    bool gyroStreamActive_ = false;
    bool encoderStreamActive_ = false;
    std::bitset<10> dzoomHeld_;  // theo số camera
    std::bitset<10> dzoomUsed_;  // camera từng được giữ, không bao giờ xóa
    std::mutex sendMutex_;
    const std::unique_ptr<PacketLogQueue> log_;

    std::mutex requestMutex_;  // một lệnh hỏi-đáp mỗi lúc (SDC 00 và 01 trả cùng ID)
    std::mutex waitMutex_;     // waiters_, bộ lọc trùng, askedKeys_ và writtenKeys_
    std::condition_variable frameArrived_;
    std::list<Waiter*> waiters_;
    std::set<std::string> askedKeys_;    // đích + ID đã từng hỏi
    std::set<std::string> writtenKeys_;  // đích + ID đã từng ghi
    std::string lastPacket_;
    std::chrono::steady_clock::time_point lastPacketAt_{};

    mutable std::mutex dataMutex_;  // telemetry_ và stats_
    Telemetry telemetry_;
    Stats stats_;

    std::atomic<bool> closing_{false};
    std::atomic<bool> aborted_{false};
    std::thread ioThread_;  // khai báo cuối: chạy sau khi mọi thành viên khác đã sẵn sàng
};

}  // namespace topotek
