// Đọc trạng thái tổng hợp, đọc ID bất kỳ và gửi lệnh thô.
#include <algorithm>
#include <stdexcept>

#include "topotek/gimbal.h"

namespace topotek {
namespace {

constexpr std::size_t kMaxRawText = 1024;

struct Query {
    const char* key;
    char dst;
    const char* id;
};
constexpr Query kInfoQueries[] = {
    {"vsn_D", 'D', "VSN"}, {"vsn_M", 'M', "VSN"}, {"serial_G", 'G', "VER"}, {"rot", 'D', "ROT"},
    {"vid", 'D', "VID"},   {"bit", 'D', "BIT"},   {"pip", 'D', "PIP"},      {"palette", 'D', "IMG"},
    {"dzm", 'D', "DZM"},   {"fog", 'D', "DFG"},   {"mul", 'M', "MUL"},      {"zom", 'M', "ZOM"},
    {"foc", 'M', "FOC"},   {"motor", 'G', "GMS"}, {"gaa", 'G', "GAA"},      {"gia", 'G', "GIA"},
    {"rec", 'D', "REC"}};

bool isPrintable(std::string_view text) {
    return std::all_of(text.begin(), text.end(), [](char c) { return c >= 0x20 && c <= 0x7E; });
}

}  // namespace

std::optional<std::string> Gimbal::read(char dst, std::string_view id, std::string_view data,
                                        Millis timeout) {
    if (std::string_view("MDEG").find(dst) == std::string_view::npos) {
        throw std::invalid_argument("destination must be one of M, D, E, G");
    }
    if (id.size() != 3 || !isPrintable(id) || data.size() > 0xFF || !isPrintable(data)) {
        throw std::invalid_argument("id must be 3 printable characters and data printable");
    }
    const auto reply = request(dst, id, data, {std::string(id)}, 0, timeout);
    return reply ? std::optional<std::string>(reply->data) : std::nullopt;
}

InfoResult Gimbal::info(Millis timeoutPerQuery) {
    InfoResult result;
    for (const Query& query : kInfoQueries) {
        result.entries.emplace_back(query.key, read(query.dst, query.id, "00", timeoutPerQuery));
    }
    result.sd = sdInfo();
    return result;
}

bool Gimbal::raw(std::string_view text) {
    if (text.empty() || text.size() > kMaxRawText || !isPrintable(text)) {
        throw std::invalid_argument("raw text must be 1..1024 printable characters");
    }
    std::string body = "#TP";
    body += options_.source;
    body += text;
    body += checksum(body);
    bool sent = false;
    {
        // Lệnh thô có thể là lệnh chuyển động: hủy gotoWait đang chạy. Gói đọc ("G2rPA200") thì không: app gửi nó đều
        // đặn để hỏi trạng thái, coi nó là chuyển động sẽ hủy nhầm mọi thứ đang chạy.
        const bool reads = text.size() > 2 && text[2] == 'r';
        std::lock_guard<std::mutex> lock(motionMutex_);
        motionEpoch_ += reads ? 0 : 1;
        sent = sendPacket(body);
    }
    motionChanged_.notify_all();
    return sent;
}

}  // namespace topotek
