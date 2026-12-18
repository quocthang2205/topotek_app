// Tìm một vật trong hình bằng các mẫu đã chụp của nó. Mẫu đầu tiên là chỗ người dùng chạm và không bao giờ đổi.
// Chỉ dùng trong target-tracker, khi có OpenCV.
#pragma once

#include <opencv2/core.hpp>
#include <vector>

struct ViewHit {
    double score = -1;  // 1 là giống hệt
    cv::Point2d centre;
    double scale = 1;  // so với lúc chạm
};

class ViewSearch {
public:
    // side: cạnh ô vuông (pixel) quanh centre lúc chạm.
    ViewSearch(const cv::Mat& image, const cv::Point2d& centre, double side);

    double contrast() const;  // của mẫu gốc: gần 0 là mảng trơn, không có gì để nhận ra
    void learn(const cv::Mat& image, const cv::Point2d& centre, double scale);
    // Tìm quanh `around`, cách tối đa `reach` pixel, ở từng cỡ scale * steps[i].
    ViewHit near(const cv::Mat& image, const cv::Point2d& around, double reach, double scale,
                 const std::vector<double>& steps) const;
    // Tìm cả hình. Có hai chỗ giống nhau thì coi như không thấy, để không nhảy sang vật khác.
    ViewHit anywhere(const cv::Mat& image, double scale) const;
    // Lúc chạm, chỗ giống vật nhất ngoài chính nó giống tới mức nào.
    double rival(const cv::Mat& image, const cv::Point2d& centre) const;

private:
    struct View {
        cv::Mat pixels;
        double scale;
        double contrast;
    };
    View crop(const cv::Mat& image, const cv::Point2d& centre, double scale) const;
    ViewHit match(const cv::Mat& image, const cv::Rect& area, const View& view, double scale, bool unique) const;

    double side_;
    std::vector<View> views_;
};
