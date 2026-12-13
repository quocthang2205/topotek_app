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
};

class Model {
public:
    explicit Model(ModelOptions options) : options_(options) {}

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
    std::uint32_t fileCounter_ = 0;
};

}  // namespace topotek::fake
