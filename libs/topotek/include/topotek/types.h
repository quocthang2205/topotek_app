// Kiểu tham số và kết quả của các lệnh.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "topotek/codec.h"
#include "topotek/limits.h"
#include "topotek/transport.h"

namespace topotek {

// Giá trị enum là mã gửi xuống gimbal.
enum class JogDir { Up = 1, Down = 2, Left = 3, Right = 4 };
enum class ZoomDir { Stop = 0, Out = 1, In = 2 };  // theo Python; PDF 2020 ghi ngược lại
enum class FocusAction { Stop = 0, Near = 1, Far = 2, Auto = 0x10, Manual = 0x11 };
enum class ApertureAction { Stop = 0, Less = 1, More = 2 };
enum class YawMode { Lock = 6, Follow = 7, Toggle = 8 };
enum class RecordAction { Stop = 0, Start = 1, Toggle = 0x0A };
enum class SnapKind { VisibleAndThermal = 1, Visible = 2, Thermal = 3, WithTemperature = 5 };
enum class DzoomStep { Up = 0x0A, Down = 0x0B, HoldUp = 0x0C, HoldDown = 0x0D, Stop = 0x0E };
enum class FogMode { Off = 0, Auto = 1, Manual = 2 };
enum class LrfMode { Stop = 0, Enable = 1, Single = 2, Continuous = 3 };

struct GimbalOptions {
    char source = 'P';  // 'P' qua UDP, 'U' qua UART
    Limits limits;
    Millis duplicateWindow{50};  // gimbal gửi mỗi gói 2 lần
};

struct MoveOptions {
    int speed = 30;  // 1..99; đơn vị chưa chốt (Python: °/s, PDF: 0.1 °/s)
    AngleMode mode = AngleMode::Gyro;
    bool force = false;  // bỏ qua Limits (vẫn bị dải s16 chặn)
};

struct GotoWaitOptions {
    MoveOptions move;
    double toleranceDeg = 0.2;
    int retries = 3;
    std::optional<int> fineSpeed;  // tốc độ cho các lần bù
    Millis timeout{20000};
    Millis pollInterval{200};
    Millis attitudeTimeout{1200};
    // Lấy từ Gimbal::motionEpoch() lúc người dùng ra lệnh. Nếu sau đó đã có stop() hay lệnh chuyển
    // động khác thì gotoWait/bench không gửi gì: lệnh chạy trên luồng phụ không được vượt Stop.
    std::optional<std::uint64_t> expectedEpoch;
};

struct GotoResult {
    bool reached = false;
    bool cancelled = false;   // có lệnh chuyển động khác (kể cả stop) chen vào
    bool sendFailed = false;
    int corrections = 0;
    std::optional<Attitude> attitude;  // lần đọc được gần nhất
};

struct BenchOptions {
    int count = 6;
    GotoWaitOptions wait;
    Millis homeDelay{3000};
    Millis settleDelay{1000};
};

struct BenchRow {
    double targetYaw = 0;
    double targetPitch = 0;
    std::optional<double> yawError;  // đọc trừ đích, độ
    std::optional<double> pitchError;
    int corrections = 0;
    bool reached = false;
    double seconds = 0;
};

struct BenchSummary {
    std::vector<BenchRow> rows;
    std::optional<double> yawMean, yawMax, pitchMean, pitchMax;  // trị tuyệt đối của sai số
    int reached = 0;
    double averageSeconds = 0;
    bool aborted = false;
};

struct SdInfo {
    std::optional<bool> cardPresent;  // chỉ có giá trị khi SDC trả lời thật
    std::optional<int> freeMb;
    std::optional<int> totalMb;
};

struct FileFeedback {
    bool success = false;  // phản hồi mở đầu "11"; với REC nghĩa là đang ghi
    std::uint32_t fileId = 0;
};

// Mã trạng thái gimbal trả cho TRC (theo driver ArduPilot AP_Mount_Topotek).
enum class TrackingState { Stopped = 0, Waiting = 1, Tracking = 2, LensUnsupported = 4 };

struct TrackResult {
    bool sent = false;
    bool cancelled = false;               // có stop() hay lệnh chuyển động khác chen vào
    std::optional<TrackingState> before;  // nullopt: gimbal không trả lời nên không gửi lệnh bám
};

struct LrfResult {
    bool sent = false;
    std::optional<double> distanceM;
    std::optional<std::string> lon;  // chỉ có khi đã nạp dữ liệu GPS/UAV cho gimbal
    std::optional<std::string> lat;
    std::string status;  // lý do khi không có khoảng cách
};

struct DzoomInfo {
    std::optional<double> thermalX;
    std::optional<double> visibleX;
    std::string raw;
};

struct InfoResult {
    std::vector<std::pair<std::string, std::optional<std::string>>> entries;
    SdInfo sd;
};

template <typename T>
struct Stamped {
    T value;
    std::chrono::steady_clock::time_point at;
};

// Giá trị mới nhất nhận được, kể cả từ gói gimbal tự phát.
struct Telemetry {
    std::optional<Stamped<Attitude>> gyro;
    std::optional<Stamped<Attitude>> encoder;
    std::optional<Stamped<Thermal>> thermal;
    std::optional<Stamped<double>> distanceM;
};

struct Stats {
    std::uint64_t received = 0;
    std::uint64_t duplicates = 0;
    std::uint64_t rejected = 0;      // gói cụt hoặc sai CRC
    std::uint64_t errorReplies = 0;  // gimbal trả ID ERE
    std::uint64_t sendFailures = 0;
    std::uint64_t logDropped = 0;    // gói không tới được logger vì logger kẹt quá lâu
};

struct RawPacket {
    bool outgoing = false;
    std::string bytes;
    std::chrono::system_clock::time_point at;
};

}  // namespace topotek
