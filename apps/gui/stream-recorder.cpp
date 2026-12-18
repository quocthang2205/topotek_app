#include "stream-recorder.h"

#include <gst/app/gstappsrc.h>
#include <gst/gst.h>

#include <string>

namespace {

constexpr GstClockTime kFinishTimeout = 3 * GST_SECOND;

// Bỏ các khung trước khung khóa đầu tiên: chúng cần khung tham chiếu không có trong file.
GstPadProbeReturn waitForKeyframe(GstPad*, GstPadProbeInfo* info, gpointer) {
    const GstBuffer* buffer = GST_PAD_PROBE_INFO_BUFFER(info);
    return GST_BUFFER_FLAG_IS_SET(buffer, GST_BUFFER_FLAG_DELTA_UNIT) ? GST_PAD_PROBE_DROP : GST_PAD_PROBE_REMOVE;
}

QString errorText(GstMessage* message) {
    GError* error = nullptr;
    gst_message_parse_error(message, &error, nullptr);
    const QString text = error ? QString::fromUtf8(error->message) : QString("lỗi không rõ");
    g_clear_error(&error);
    return text;
}

std::string codecOf(const GstCaps* caps) {
    const char* name = gst_structure_get_string(gst_caps_get_structure(caps, 0), "encoding-name");
    return name ? name : "";
}

}  // namespace

StreamRecorder::~StreamRecorder() {
    stop();
    forgetStream();
}

void StreamRecorder::submit(GstSample* sample) {
    std::lock_guard<std::mutex> lock(mutex_);
    GstCaps* caps = gst_sample_get_caps(sample);
    if (caps && caps != caps_) {
        gst_caps_replace(&caps_, caps);
    }
    if (input_) {
        gst_app_src_push_sample(GST_APP_SRC(input_), sample);
    }
}

bool StreamRecorder::hasStream() {
    std::lock_guard<std::mutex> lock(mutex_);
    return caps_ != nullptr;
}

void StreamRecorder::forgetStream() {
    std::lock_guard<std::mutex> lock(mutex_);
    gst_caps_replace(&caps_, nullptr);
}

QString StreamRecorder::start(const QString& path) {
    if (pipeline_) {
        return "đang ghi rồi";
    }
    std::string codec;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!caps_) {
            return "chưa có video để ghi";
        }
        codec = codecOf(caps_);
    }
    const char* chain = codec == "H265"   ? "rtph265depay ! h265parse name=parse"
                        : codec == "H264" ? "rtph264depay ! h264parse name=parse"
                                          : nullptr;
    if (!chain) {
        return "chưa hỗ trợ ghi codec " + QString::fromStdString(codec);
    }
    GError* error = nullptr;
    const std::string description = std::string("appsrc name=in is-live=true format=time ! ") + chain +
                                    " ! matroskamux offset-to-zero=true ! filesink name=out";
    GstElement* pipeline = gst_parse_launch(description.c_str(), &error);
    if (error || !pipeline) {
        const QString text = error ? QString::fromUtf8(error->message) : QString("không dựng được pipeline ghi");
        g_clear_error(&error);
        if (pipeline) {
            gst_object_unref(pipeline);
        }
        return text;
    }
    // Gán bằng thuộc tính để ký tự trong đường dẫn không lọt vào cú pháp pipeline.
    GstElement* out = gst_bin_get_by_name(GST_BIN(pipeline), "out");
    g_object_set(out, "location", path.toUtf8().constData(), nullptr);
    gst_object_unref(out);
    GstElement* parse = gst_bin_get_by_name(GST_BIN(pipeline), "parse");
    GstPad* parsed = gst_element_get_static_pad(parse, "src");
    gst_pad_add_probe(parsed, GST_PAD_PROBE_TYPE_BUFFER, waitForKeyframe, nullptr, nullptr);
    gst_object_unref(parsed);
    gst_object_unref(parse);

    pipeline_ = pipeline;
    if (gst_element_set_state(pipeline_, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        const QString reason = takeError();
        gst_element_set_state(pipeline_, GST_STATE_NULL);
        gst_object_unref(pipeline_);
        pipeline_ = nullptr;
        return reason.isEmpty() ? QString("không mở được file để ghi") : reason;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    input_ = gst_bin_get_by_name(GST_BIN(pipeline_), "in");
    return {};
}

QString StreamRecorder::stop() {
    if (!pipeline_) {
        return {};
    }
    GstElement* input = nullptr;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::swap(input, input_);
    }
    if (input) {
        gst_app_src_end_of_stream(GST_APP_SRC(input));
        gst_object_unref(input);
    }
    // Chờ EOS đi hết: matroskamux ghi thời lượng và bảng tua ở bước này.
    GstBus* bus = gst_element_get_bus(pipeline_);
    GstMessage* message = gst_bus_timed_pop_filtered(
        bus, kFinishTimeout, static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));
    gst_object_unref(bus);
    QString result;
    if (!message) {
        result = "không đóng file kịp, đoạn cuối hoặc bảng tua có thể thiếu";
    } else if (GST_MESSAGE_TYPE(message) == GST_MESSAGE_ERROR) {
        result = errorText(message);
    }
    if (message) {
        gst_message_unref(message);
    }
    gst_element_set_state(pipeline_, GST_STATE_NULL);
    gst_object_unref(pipeline_);
    pipeline_ = nullptr;
    return result;
}

QString StreamRecorder::takeError() {
    if (!pipeline_) {
        return {};
    }
    GstBus* bus = gst_element_get_bus(pipeline_);
    GstMessage* message = gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR);
    gst_object_unref(bus);
    if (!message) {
        return {};
    }
    const QString text = errorText(message);
    gst_message_unref(message);
    return text;
}
