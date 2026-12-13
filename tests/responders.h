// Kịch bản trả lời cho MockTransport.
#pragma once

#include <map>

#include "mock_transport.h"

namespace test {

// Trả lời gói hỏi (rw = 'r') theo khóa "ID" hoặc "ID:data"; GIC được trả bằng ID GIA như máy thật.
inline void answerReads(Rig& rig, std::map<std::string, std::string> dataByKey) {
    std::lock_guard<std::mutex> lock(rig.mock->mutex);
    rig.mock->respond = [dataByKey](const std::string& sent) -> std::vector<std::string> {
        const auto request = topotek::parseFrame(sent);
        if (!request || request->rw != 'r') {
            return {};
        }
        auto found = dataByKey.find(request->id + ":" + request->data);
        if (found == dataByKey.end()) {
            found = dataByKey.find(request->id);
        }
        if (found == dataByKey.end()) {
            return {};
        }
        const std::string id = request->id == "GIC" ? "GIA" : request->id;
        return {topotek::buildFrame(request->dst, request->src, 'r', id, found->second)};
    };
}

// Trả các gói cho trước khi thấy một lệnh ghi có ID tương ứng.
inline void answerWrite(Rig& rig, const std::string& id, std::vector<std::string> replies) {
    std::lock_guard<std::mutex> lock(rig.mock->mutex);
    rig.mock->respond = [id, replies](const std::string& sent) -> std::vector<std::string> {
        const auto request = topotek::parseFrame(sent);
        return request && request->id == id ? replies : std::vector<std::string>{};
    };
}

}  // namespace test
