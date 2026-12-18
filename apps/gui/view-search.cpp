#include "view-search.h"

#include <algorithm>
#include <opencv2/imgproc.hpp>

namespace {

constexpr double kCore = 0.6;  // chỉ lấy phần giữa ô: rìa ô là nền, đổi liên tục khi vật di chuyển
constexpr int kMinSample = 8;
constexpr std::size_t kMaxViews = 4;
constexpr double kEnough = 0.8;        // mẫu gốc đã khớp cỡ này thì khỏi thử mẫu học thêm
constexpr double kMinContrastKept = 0.4;  // mảng gần trơn vẫn có thể cho điểm cao vì điểm số không xét độ tương phản
constexpr double kRivalMargin = 0.08;

double contrastOf(const cv::Mat& pixels) {
    cv::Mat grey;
    cv::cvtColor(pixels, grey, cv::COLOR_BGR2GRAY);
    cv::Scalar mean;
    cv::Scalar deviation;
    cv::meanStdDev(grey, mean, deviation);
    return deviation[0];
}

cv::Rect boundsOf(const cv::Mat& image) {
    return {0, 0, image.cols, image.rows};
}

// Điểm cao nhất sau khi bỏ qua vùng quanh `at` (tọa độ trong scores).
double bestAwayFrom(cv::Mat& scores, const cv::Point& at, const cv::Size& size) {
    cv::rectangle(scores, cv::Rect(at - cv::Point(size.width / 2, size.height / 2), size), cv::Scalar(-1), cv::FILLED);
    double best = 0;
    cv::minMaxLoc(scores, nullptr, &best);
    return best;
}

}  // namespace

ViewSearch::ViewSearch(const cv::Mat& image, const cv::Point2d& centre, double side) : side_(side) {
    views_.push_back(crop(image, centre, 1.0));
}

double ViewSearch::contrast() const {
    return views_.front().contrast;
}

ViewSearch::View ViewSearch::crop(const cv::Mat& image, const cv::Point2d& centre, double scale) const {
    const int size = std::max(kMinSample, cvRound(side_ * kCore * scale));
    const cv::Rect area = cv::Rect(cvRound(centre.x - size / 2.0), cvRound(centre.y - size / 2.0), size, size) &
                          boundsOf(image);
    const cv::Mat pixels = image(area).clone();
    return {pixels, scale, contrastOf(pixels)};
}

void ViewSearch::learn(const cv::Mat& image, const cv::Point2d& centre, double scale) {
    if (views_.size() >= kMaxViews) {
        views_.erase(views_.begin() + 1);  // bỏ mẫu học cũ nhất, không bao giờ bỏ mẫu gốc
    }
    views_.push_back(crop(image, centre, scale));
}

ViewHit ViewSearch::match(const cv::Mat& image, const cv::Rect& area, const View& view, double scale,
                          bool unique) const {
    const double resize = scale / view.scale;
    const cv::Size size(cvRound(view.pixels.cols * resize), cvRound(view.pixels.rows * resize));
    if (size.width < kMinSample || size.height < kMinSample || size.width > area.width || size.height > area.height) {
        return {};
    }
    cv::Mat sample = view.pixels;
    if (size != sample.size()) {
        cv::resize(view.pixels, sample, size, 0, 0, resize < 1 ? cv::INTER_AREA : cv::INTER_LINEAR);
    }
    cv::Mat scores;
    cv::matchTemplate(image(area), sample, scores, cv::TM_CCOEFF_NORMED);
    double best = 0;
    cv::Point at;
    cv::minMaxLoc(scores, nullptr, &best, nullptr, &at);
    const cv::Rect found(area.tl() + at, size);
    if (contrastOf(image(found)) < kMinContrastKept * view.contrast) {
        return {};
    }
    if (unique && bestAwayFrom(scores, at, size) > best - kRivalMargin) {
        return {};
    }
    return {best, {found.x + size.width / 2.0, found.y + size.height / 2.0}, scale};
}

double ViewSearch::rival(const cv::Mat& image, const cv::Point2d& centre) const {
    const cv::Size size = views_.front().pixels.size();
    cv::Mat scores;
    cv::matchTemplate(image, views_.front().pixels, scores, cv::TM_CCOEFF_NORMED);
    return bestAwayFrom(scores, {cvRound(centre.x - size.width / 2.0), cvRound(centre.y - size.height / 2.0)}, size);
}

ViewHit ViewSearch::near(const cv::Mat& image, const cv::Point2d& around, double reach, double scale,
                         const std::vector<double>& steps) const {
    ViewHit best;
    for (const View& view : views_) {
        for (const double step : steps) {
            const double half = side_ * kCore * scale * step / 2 + reach;
            const cv::Rect area = cv::Rect(cv::Point(cvFloor(around.x - half), cvFloor(around.y - half)),
                                           cv::Point(cvCeil(around.x + half), cvCeil(around.y + half))) &
                                  boundsOf(image);
            const ViewHit hit = match(image, area, view, scale * step, false);
            if (hit.score > best.score) {
                best = hit;
            }
        }
        if (best.score >= kEnough) {
            break;
        }
    }
    return best;
}

ViewHit ViewSearch::anywhere(const cv::Mat& image, double scale) const {
    ViewHit best;
    for (const double step : {1.0, 0.85, 1.18}) {
        const ViewHit hit = match(image, boundsOf(image), views_.front(), scale * step, true);
        if (hit.score > best.score) {
            best = hit;
        }
    }
    return best;
}
