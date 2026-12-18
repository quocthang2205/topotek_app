#include "video-pipeline.h"

#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <cstring>

#include "rtsp-setup-url.h"

namespace {

constexpr int kBusPollMs = 100;
constexpr int kRetryMs = 3000;

// Chép ra QImage vì buffer chỉ sống trong callback.
QImage toImage(GstSample* sample) {
    GstVideoInfo info;
    GstCaps* caps = gst_sample_get_caps(sample);
    if (!caps || !gst_video_info_from_caps(&info, caps) || GST_VIDEO_INFO_FORMAT(&info) != GST_VIDEO_FORMAT_BGRx) {
        return {};
    }
    GstVideoFrame frame;
    if (!gst_video_frame_map(&frame, &info, gst_sample_get_buffer(sample), GST_MAP_READ)) {
        return {};
    }
    QImage image(GST_VIDEO_INFO_WIDTH(&info), GST_VIDEO_INFO_HEIGHT(&info), QImage::Format_RGB32);
    const auto* source = static_cast<const uchar*>(GST_VIDEO_FRAME_PLANE_DATA(&frame, 0));
    const int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);
    for (int y = 0; y < image.height(); ++y) {
        std::memcpy(image.scanLine(y), source + y * stride, static_cast<std::size_t>(image.width()) * 4);
    }
    gst_video_frame_unmap(&frame);
    return image;
}

GstFlowReturn onSample(GstAppSink* sink, gpointer user) {
    GstSample* sample = gst_app_sink_pull_sample(sink);
    if (sample) {
        static_cast<VideoPipeline*>(user)->submit(toImage(sample));
        gst_sample_unref(sample);
    }
    return GST_FLOW_OK;
}

GstFlowReturn onRtp(GstAppSink* sink, gpointer user) {
    GstSample* sample = gst_app_sink_pull_sample(sink);
    if (sample) {
        static_cast<VideoPipeline*>(user)->recorder().submit(sample);
        gst_sample_unref(sample);
    }
    return GST_FLOW_OK;
}

QString takeError(GError* error) {
    const QString text = error ? QString::fromUtf8(error->message) : QString("lỗi không rõ");
    g_clear_error(&error);
    return text;
}

}  // namespace

VideoPipeline::VideoPipeline(QObject* parent) : QObject(parent) {
    busTimer_.setInterval(kBusPollMs);
    retryTimer_.setInterval(kRetryMs);
    retryTimer_.setSingleShot(true);
    connect(&busTimer_, &QTimer::timeout, this, &VideoPipeline::checkBus);
    connect(&retryTimer_, &QTimer::timeout, this, &VideoPipeline::launch);
}

VideoPipeline::~VideoPipeline() {
    teardown();
}

void VideoPipeline::setTimings(int retryMs, int stallMs) {
    retryTimer_.setInterval(retryMs);
    stallMs_ = stallMs;
}

void VideoPipeline::start(const QString& description, const QString& location) {
    stop();
    description_ = description;
    location_ = location;
    launch();
}

void VideoPipeline::stop() {
    retryTimer_.stop();
    teardown();
    emit statusChanged("video tắt");
    emit stopped();
}

void VideoPipeline::launch() {
    GError* error = nullptr;
    if (!gst_init_check(nullptr, nullptr, &error)) {
        fail(takeError(error));
        return;
    }
    pipeline_ = gst_parse_launch(description_.toUtf8().constData(), &error);
    if (error || !pipeline_) {
        fail(takeError(error));
        return;
    }
    GstElement* sink = gst_bin_get_by_name(GST_BIN(pipeline_), "sink");
    if (!sink) {
        fail("pipeline thiếu appsink name=sink");
        return;
    }
    GstAppSinkCallbacks callbacks{};
    callbacks.new_sample = onSample;
    gst_app_sink_set_callbacks(GST_APP_SINK(sink), &callbacks, this, nullptr);
    gst_object_unref(sink);
    if (GstElement* encoded = gst_bin_get_by_name(GST_BIN(pipeline_), "rtp")) {
        GstAppSinkCallbacks taps{};
        taps.new_sample = onRtp;
        gst_app_sink_set_callbacks(GST_APP_SINK(encoded), &taps, this, nullptr);
        gst_object_unref(encoded);
    }
    if (GstElement* source = gst_bin_get_by_name(GST_BIN(pipeline_), "src")) {
        if (!location_.isEmpty()) {
            g_object_set(source, "location", location_.toUtf8().constData(), nullptr);
            installRtspSetupFix(source, location_.toUtf8());
        }
        gst_object_unref(source);
    }
    if (gst_element_set_state(pipeline_, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        fail("không chạy được pipeline");
        return;
    }
    sinceFrame_.start();
    busTimer_.start();
    emit statusChanged("đang chờ khung hình...");
}

void VideoPipeline::fail(const QString& reason) {
    teardown();
    emit statusChanged(QString("video lỗi: %1 (thử lại sau %2 s)").arg(reason).arg(retryTimer_.interval() / 1000.0));
    retryTimer_.start();
}

// set_state(NULL) đợi các luồng streaming dừng, nên sau đó callback không còn chạy.
void VideoPipeline::teardown() {
    busTimer_.stop();
    if (pipeline_) {
        gst_element_set_state(pipeline_, GST_STATE_NULL);
        gst_object_unref(pipeline_);
        pipeline_ = nullptr;
    }
    // Nối lại thì mốc thời gian và codec có thể khác, không ghi tiếp vào file cũ được.
    finishRecording("video bị ngắt");
    recorder_.forgetStream();
    std::lock_guard<std::mutex> lock(frameMutex_);
    latest_ = QImage();
}

QString VideoPipeline::startRecording(const QString& path) {
    return recorder_.start(path);
}

void VideoPipeline::stopRecording() {
    finishRecording({});
}

void VideoPipeline::finishRecording(const QString& cause) {
    if (!recorder_.isRecording()) {
        return;
    }
    const QString problem = recorder_.stop();
    emit recordingStopped(problem.isEmpty() ? cause : problem);
}

void VideoPipeline::checkBus() {
    if (!pipeline_) {
        return;
    }
    if (const QString problem = recorder_.takeError(); !problem.isEmpty()) {
        finishRecording(problem);
    }
    GstBus* bus = gst_element_get_bus(pipeline_);
    GstMessage* message = gst_bus_pop_filtered(bus, static_cast<GstMessageType>(GST_MESSAGE_ERROR | GST_MESSAGE_EOS));
    gst_object_unref(bus);
    if (message) {
        QString reason = "hết luồng (EOS)";
        if (GST_MESSAGE_TYPE(message) == GST_MESSAGE_ERROR) {
            GError* error = nullptr;
            gst_message_parse_error(message, &error, nullptr);
            reason = takeError(error);
        }
        gst_message_unref(message);
        fail(reason);
    } else if (sinceFrame_.elapsed() > stallMs_) {
        fail("không có khung hình mới");
    }
}

void VideoPipeline::submit(const QImage& image) {
    if (image.isNull()) {
        return;
    }
    std::lock_guard<std::mutex> lock(frameMutex_);
    latest_ = image;
    if (!posted_) {
        posted_ = true;
        QMetaObject::invokeMethod(this, [this] { deliver(); }, Qt::QueuedConnection);
    }
}

void VideoPipeline::deliver() {
    QImage image;
    {
        std::lock_guard<std::mutex> lock(frameMutex_);
        posted_ = false;
        image.swap(latest_);
    }
    if (pipeline_ && !image.isNull()) {
        sinceFrame_.restart();
        emit frameReady(image);
    }
}
