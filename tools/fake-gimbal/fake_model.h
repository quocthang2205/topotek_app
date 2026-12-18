// Trạng thái giả của gimbal và gói trả lời, dựng theo bảng lệnh. Không phản ánh máy thật.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "topotek/codec.h"
#include "topotek/packet.h"

namespace topotek::fake {

struct ModelOptions {
    double shortfall = 0;  // phần góc bị thiếu so với lệnh, ví dụ 0.15
    bool frozen = false;   // nhận lệnh nhưng không quay
    bool noCard = false;            // SDC trả NNNNN
    bool noRecordFeedback = false;  // REC chỉ đổi trạng thái, không trả số file
    int angleReplies = -1;          // trả lời GIC chừng này lần rồi im; -1: luôn trả lời
    double rateSeconds = 0;         // mỗi gói GSM quay trong bấy nhiêu giây; 0: GSM không làm góc đổi
    std::string tracking = "01";  // trạng thái TRC lúc đầu; rỗng: không trả lời câu hỏi TRC
};

class Model {
public:
    explicit Model(ModelOptions options) : options_(options), tracking_(options.tracking) {}

    std::vector<std::string> handle(const Frame& request);
    std::vector<std::string> streamPackets() const;  // GIA/GAC khi đang bật luồng
    std::string thermalPacket() const;
    Attitude attitude() const { return attitude_; }

private:
    std::string attitudeData() const;
    std::string queryData(const Frame& request) const;
    void applyWrite(const Frame& request, std::vector<std::string>& replies);
    void move(double& axis, const std::string& data, std::size_t offset);

    ModelOptions options_;
    Attitude attitude_;
    bool gyroStream_ = false;
    bool encoderStream_ = false;
    std::string tracking_;
    std::uint32_t fileCounter_ = 0;
    int angleQueries_ = 0;
    bool recording_ = false;
};

}  // namespace topotek::fake
