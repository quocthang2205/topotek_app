#include "target-tracker.h"

#ifdef TOPOTEK_HAS_OPENCV

#include <algorithm>
#include <cmath>
#include <opencv2/imgproc.hpp>
#include <opencv2/tracking.hpp>

#include "osd-text.h"
#include "view-search.h"

namespace {

constexpr int kWorkWidth = 640;  // đủ chi tiết để bám, nhỏ hơn 1080p để kịp 30 khung/s
constexpr double kMinBox = 16;
constexpr double kMinContrast = 6.0;  // mảng trơn (tường, trời) không có gì để bám
constexpr double kSure = 0.7;         // khớp mẫu cỡ này thì tin vị trí của mẫu
constexpr double kWeak = 0.45;        // dưới mức này thì chỗ CSRT chỉ không còn là vật đã chọn
constexpr double kLearnFrom = 0.6;
constexpr double kLearnBelow = 0.8;
constexpr int kLearnEvery = 10;       // khung
constexpr double kFoundAnywhere = 0.75;
constexpr int kWideEvery = 3;         // tìm cả hình tốn hơn tìm quanh chỗ cũ
constexpr double kMinScale = 0.25;
constexpr double kMaxScale = 5.0;

cv::Mat shrink(const QImage& frame) {
    const QImage image = frame.format() == QImage::Format_RGB32 ? frame : frame.convertToFormat(QImage::Format_RGB32);
    const cv::Mat view(image.height(), image.width(), CV_8UC4, const_cast<uchar*>(image.constBits()),
                       static_cast<std::size_t>(image.bytesPerLine()));
    cv::Mat small;
    const int height = std::max(1, image.height() * kWorkWidth / image.width());
    cv::resize(view, small, {kWorkWidth, height}, 0, 0, cv::INTER_AREA);
    cv::Mat out;
    cv::cvtColor(small, out, cv::COLOR_BGRA2BGR);
    eraseOsdText(view, out);
    return out;
}

cv::Rect2d boxAt(const cv::Point2d& centre, double side) {
    return {centre.x - side / 2, centre.y - side / 2, side, side};
}

bool whole(const cv::Rect2d& box, const cv::Mat& image) {
    return box.x >= 0 && box.y >= 0 && box.br().x <= image.cols && box.br().y <= image.rows;
}

}  // namespace

// CSRT theo được vật đổi dáng và nhòe, nhưng trôi dần và không biết mình đã trôi. Mẫu chụp lúc chạm thì không trôi.
// Vì vậy vị trí lấy theo mẫu khi mẫu còn khớp, CSRT chỉ đỡ những lúc mẫu không khớp.
struct TargetTracker::Impl {
    ViewSearch views;
    cv::Ptr<cv::Tracker> follower;
    double side;
    cv::Point2d centre;
    cv::Point2d velocity;
    double scale = 1;
    bool visible = true;
    bool hasTwin;  // trong hình có vật khác giống nó: khuất thì chỉ tìm quanh chỗ cũ, tìm xa sẽ nhận nhầm
    int sinceLearn = 0;
    int hiddenFrames = 0;

    Impl(const cv::Mat& image, const cv::Point2d& at, double boxSide) : views(image, at, boxSide), side(boxSide) {
        centre = at;
        hasTwin = views.rival(image, at) >= kSure;
    }

    double size() const { return side * scale; }

    void restartFollower(const cv::Mat& image) {
        follower.release();
        const cv::Rect box = cv::Rect(boxAt(centre, size())) & cv::Rect(0, 0, image.cols, image.rows);
        if (box.width >= kMinBox / 2 && box.height >= kMinBox / 2) {
            follower = cv::TrackerCSRT::create();
            follower->init(image, box);
        }
    }

    void moveTo(const ViewHit& hit) {
        velocity = visible ? hit.centre - centre : cv::Point2d();
        centre = hit.centre;
        scale = std::clamp(hit.scale, kMinScale, kMaxScale);
        visible = true;
        hiddenFrames = 0;
    }

    double follow(const cv::Mat& image) {
        const ViewHit sample = views.near(image, centre + velocity, size() * 0.75 + cv::norm(velocity), scale,
                                          {1.0, 0.96, 1.04});
        cv::Rect guess;
        const bool guessed = follower && follower->update(image, guess);
        const cv::Point2d guessCentre(guess.x + guess.width / 2.0, guess.y + guess.height / 2.0);
        double score = sample.score;
        if (score >= kSure) {
            moveTo(sample);
            if (!guessed || cv::norm(guessCentre - centre) > size() * 0.15) {
                restartFollower(image);
            }
        } else {
            if (!guessed) {
                return 0;
            }
            // Chỗ CSRT chỉ vẫn phải giống vật. Lấy đúng chỗ khớp nhất quanh đó, không lấy ô của CSRT.
            const ViewHit checked = views.near(image, guessCentre, size() * 0.15, scale, {1.0});
            score = checked.score;
            if (score < kWeak) {
                return 0;
            }
            moveTo(checked);
        }
        ++sinceLearn;
        // Ô lấn ra ngoài mép hình thì phần giữa đã lẫn nền: học lúc đó là học nhầm.
        if (score >= kLearnFrom && score < kLearnBelow && sinceLearn >= kLearnEvery &&
            whole(boxAt(centre, size()), image)) {
            views.learn(image, centre, scale);
            sinceLearn = 0;
        }
        return score;
    }

    double search(const cv::Mat& image) {
        ViewHit hit = views.near(image, centre, size() * 1.5, scale, {1.0});
        if (hit.score < kSure) {
            if (hasTwin || hiddenFrames++ % kWideEvery != 0) {
                return 0;
            }
            hit = views.anywhere(image, scale);
            if (hit.score < kFoundAnywhere) {
                return 0;
            }
        }
        moveTo(hit);
        restartFollower(image);
        return hit.score;
    }

    Result result(const cv::Mat& image, double score) const {
        const cv::Rect2d box = boxAt(centre, size());
        return {visible ? State::Tracking : State::Hidden,
                QRectF(box.x / image.cols, box.y / image.rows, box.width / image.cols, box.height / image.rows), score};
    }
};

TargetTracker::TargetTracker() = default;
TargetTracker::~TargetTracker() = default;

bool TargetTracker::available() {
    return true;
}

QString TargetTracker::start(const QImage& frame, const QPointF& centre, double size) {
    impl_.reset();
    if (frame.isNull()) {
        return "chưa có hình";
    }
    try {
        const cv::Mat image = shrink(frame);
        const double side = std::max(kMinBox, size * image.cols);
        const cv::Point2d at(centre.x() * image.cols, centre.y() * image.rows);
        if (!whole(boxAt(at, side * 0.6), image)) {
            return "chọn sát mép hình quá";
        }
        auto next = std::make_unique<Impl>(image, at, side);
        if (next->views.contrast() < kMinContrast) {
            return "chỗ này trơn quá, chọn chỗ có chi tiết";
        }
        next->restartFollower(image);
        impl_ = std::move(next);
        return {};
    } catch (const cv::Exception& failure) {
        return QString("OpenCV: ") + failure.what();
    }
}

TargetTracker::Result TargetTracker::update(const QImage& frame) {
    if (!impl_ || frame.isNull()) {
        return {};
    }
    try {
        const cv::Mat image = shrink(frame);
        const double score = impl_->visible ? impl_->follow(image) : impl_->search(image);
        if (score <= 0) {
            impl_->visible = false;
        }
        return impl_->result(image, score);
    } catch (const cv::Exception&) {
        impl_.reset();
        return {};
    }
}

#else

struct TargetTracker::Impl {};
TargetTracker::TargetTracker() = default;
TargetTracker::~TargetTracker() = default;
bool TargetTracker::available() {
    return false;
}
QString TargetTracker::start(const QImage&, const QPointF&, double) {
    return "app này được dựng không có OpenCV";
}
TargetTracker::Result TargetTracker::update(const QImage&) {
    return {};
}

#endif
