#include "osd-text.h"

#include <opencv2/imgproc.hpp>
#include <opencv2/photo.hpp>

namespace {

// Các dòng chữ đo trên hình 1080p của KHY10S90, tính theo phần của bề rộng và chiều cao.
constexpr double kLeft = 0.01;
constexpr double kRight = 0.18;
struct Row {
    double top;
    double bottom;
};
constexpr Row kRows[] = {{0.05, 0.12}, {0.295, 0.355}, {0.885, 0.945}, {0.95, 1.0}};

// Nét chữ là trắng nằm sát viền đen tuyệt đối. Cảnh thật hiếm có cặp này, và chỉ xét trong các dòng trên.
constexpr int kWhite = 200;
constexpr int kBlack = 30;
constexpr int kMinPixels = 40;

cv::Mat glyphs(const cv::Mat& area) {
    cv::Mat channels[4];
    cv::split(area, channels);
    cv::Mat low;
    cv::Mat high;
    cv::min(channels[0], channels[1], low);
    cv::min(low, channels[2], low);
    cv::max(channels[0], channels[1], high);
    cv::max(high, channels[2], high);
    const cv::Mat white = low >= kWhite;
    const cv::Mat black = high <= kBlack;
    const int reach = std::max(3, area.cols / 45) | 1;
    const cv::Mat kernel = cv::Mat::ones(reach, reach, CV_8U);
    cv::Mat nearWhite;
    cv::Mat nearBlack;
    cv::dilate(white, nearWhite, kernel);
    cv::dilate(black, nearBlack, kernel);
    return (white & nearBlack) | (black & nearWhite);
}

}  // namespace

void eraseOsdText(const cv::Mat& frame, cv::Mat& small) {
    const cv::Rect picture(0, 0, small.cols, small.rows);
    for (const Row& row : kRows) {
        const auto part = [&](const cv::Mat& image) {
            return cv::Rect(cv::Point(cvFloor(kLeft * image.cols), cvFloor(row.top * image.rows)),
                            cv::Point(cvCeil(kRight * image.cols), cvCeil(row.bottom * image.rows))) &
                   cv::Rect(0, 0, image.cols, image.rows);
        };
        const cv::Mat found = glyphs(frame(part(frame)));
        if (cv::countNonZero(found) < kMinPixels) {
            continue;
        }
        const cv::Rect target = part(small);
        cv::Mat mask;
        cv::resize(found, mask, target.size(), 0, 0, cv::INTER_AREA);
        mask = mask > 0;
        cv::dilate(mask, mask, cv::Mat::ones(3, 3, CV_8U));
        // Lấy rộng thêm quanh dòng chữ để có màu nền mà lấp vào.
        const cv::Rect wide = cv::Rect(target.x - 4, target.y - 4, target.width + 8, target.height + 8) & picture;
        cv::Mat wideMask = cv::Mat::zeros(wide.size(), CV_8U);
        mask.copyTo(wideMask(target - wide.tl()));
        cv::Mat filled;
        cv::inpaint(small(wide), wideMask, filled, 3, cv::INPAINT_TELEA);
        filled.copyTo(small(wide));
    }
}
