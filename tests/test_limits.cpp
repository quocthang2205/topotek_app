#include <cstdio>
#include <fstream>
#include <unistd.h>

#include "test_support.h"
#include "topotek/limits.h"

using namespace topotek;

namespace {

std::optional<Limits> loadText(const std::string& text, std::string& error) {
    const std::string path = "limits_test_" + std::to_string(::getpid()) + ".conf";
    std::ofstream(path) << text;
    const auto limits = loadLimits(path, error);
    std::remove(path.c_str());
    return limits;
}

}  // namespace

TEST_CASE(defaultsFollowPythonLibrary) {
    const Limits limits;
    CHECK(limits.yawMin == -280 && limits.yawMax == 280);
    CHECK(limits.pitchMin == -30 && limits.pitchMax == 120);
}

TEST_CASE(loadsPartialFileWithComments) {
    std::string error;
    const auto limits = loadText("# T series\nyaw_min = -150\nyaw_max=150  # PDF\n\n", error);
    CHECK(limits && limits->yawMin == -150 && limits->yawMax == 150 && limits->pitchMax == 120);
}

TEST_CASE(rejectsBadFiles) {
    std::string error;
    for (const char* text : {"yaw_min=abc", "yaw_min=10deg", "yaw_min=nan", "yaw_max=400", "typo=1",
                             "yaw_min 1", "yaw_min=10\nyaw_max=-10", "pitch_min=", "yaw_min=+5"}) {
        error.clear();
        CHECK(!loadText(text, error));
        CHECK(!error.empty());
    }
    CHECK(!loadLimits("/nonexistent/limits.conf", error));
}
