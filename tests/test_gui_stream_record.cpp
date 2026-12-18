// Ghi stream dùng video tổng hợp: file phải mở lại được, bắt đầu bằng keyframe và lỗi không làm chết preview.
#include <gst/app/gstappsink.h>
#include <gst/gst.h>

#include <QDir>
#include <QFile>
#include <QPlainTextEdit>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <atomic>
#include <iostream>

#include "gui_rig.h"
#include "test_support.h"

namespace {

struct StreamRig {
    QApplication& application = test::app();
    MainWindow window;

    StreamRig() {
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window)) throw std::runtime_error("window did not become active");
    }
};

struct Codec {
    const char* name;
    const char* encoder;
    const char* parse;
    const char* pay;
    const char* depay;
};

const Codec kH264{"H264", "x264enc", "h264parse", "rtph264pay", "rtph264depay"};
const Codec kH265{"H265", "x265enc", "h265parse", "rtph265pay", "rtph265depay"};

bool available(const Codec& codec) {
    GError* initError = nullptr;
    if (!gst_init_check(nullptr, nullptr, &initError)) {
        std::cout << "SKIP " << codec.name << ": "
                  << (initError ? initError->message : "không khởi tạo được GStreamer") << "\n";
        g_clear_error(&initError);
        return false;
    }
    for (const char* name : {codec.encoder, codec.parse, codec.pay, codec.depay, "matroskamux", "matroskademux"}) {
        GstElementFactory* factory = gst_element_factory_find(name);
        if (!factory) {
            std::cout << "SKIP " << codec.name << ": thiếu GStreamer element " << name << "\n";
            return false;
        }
        gst_object_unref(factory);
    }
    return true;
}

QString pipelineFor(const Codec& codec) {
    return QString("videotestsrc is-live=true pattern=ball ! video/x-raw,width=320,height=240,framerate=20/1 ! "
                   "%1 key-int-max=10 ! %2 config-interval=-1 ! %3 pt=96 config-interval=1 ! "
                   "application/x-rtp,media=video,encoding-name=%4,payload=96 ! tee name=encoded "
                   "encoded. ! queue ! appsink name=rtp sync=false async=false "
                   "encoded. ! queue ! %5 ! decodebin ! videoconvert ! video/x-raw,format=BGRx ! "
                   "appsink name=sink max-buffers=1 drop=true sync=false")
        .arg(codec.encoder, codec.parse, codec.pay, codec.name, codec.depay);
}

QPushButton* recordButton(StreamRig& rig, const QString& folder) {
    auto* button = rig.window.findChild<QPushButton*>("recordStream");
    button->setProperty("recordFolder", folder);
    return button;
}

QStringList files(const QTemporaryDir& directory) {
    return QDir(directory.path()).entryList({"*.mkv"}, QDir::Files, QDir::Name);
}

bool waitForVideo(StreamRig& rig, const Codec& codec) {
    rig.window.video()->startPipeline(pipelineFor(codec));
    return test::pumpUntil([&] { return rig.window.video()->pipeline()->recorder().hasStream() &&
                                      rig.window.video()->frameSize() == QSize(320, 240); }, 15000);
}

int decodedFrames(const QString& path) {
    GError* error = nullptr;
    GstElement* pipeline = gst_parse_launch(
        "filesrc name=file ! matroskademux ! decodebin ! videoconvert ! appsink name=decoded sync=false", &error);
    if (error || !pipeline) {
        g_clear_error(&error);
        return -1;
    }
    GstElement* file = gst_bin_get_by_name(GST_BIN(pipeline), "file");
    g_object_set(file, "location", path.toUtf8().constData(), nullptr);
    gst_object_unref(file);
    GstElement* sink = gst_bin_get_by_name(GST_BIN(pipeline), "decoded");
    std::atomic<int> count{0};
    GstAppSinkCallbacks callbacks{};
    callbacks.new_sample = [](GstAppSink* appSink, gpointer data) {
        GstSample* sample = gst_app_sink_pull_sample(appSink);
        if (sample) {
            ++*static_cast<std::atomic<int>*>(data);
            gst_sample_unref(sample);
        }
        return GST_FLOW_OK;
    };
    gst_app_sink_set_callbacks(GST_APP_SINK(sink), &callbacks, &count, nullptr);
    gst_object_unref(sink);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    GstBus* bus = gst_element_get_bus(pipeline);
    GstMessage* end = gst_bus_timed_pop_filtered(bus, 10 * GST_SECOND,
        static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));
    if (end) gst_message_unref(end);
    gst_object_unref(bus);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    return end ? count.load() : -1;
}

bool startsWithKeyframe(const QString& path, const Codec& codec) {
    GError* error = nullptr;
    const QString description = QString("filesrc name=file ! matroskademux ! %1 ! appsink name=encoded sync=false")
                                    .arg(codec.parse);
    GstElement* pipeline = gst_parse_launch(description.toUtf8().constData(), &error);
    if (error || !pipeline) {
        g_clear_error(&error);
        return false;
    }
    GstElement* file = gst_bin_get_by_name(GST_BIN(pipeline), "file");
    g_object_set(file, "location", path.toUtf8().constData(), nullptr);
    gst_object_unref(file);
    GstElement* sink = gst_bin_get_by_name(GST_BIN(pipeline), "encoded");
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    GstSample* sample = gst_app_sink_try_pull_sample(GST_APP_SINK(sink), 5 * GST_SECOND);
    const bool keyframe = sample && !GST_BUFFER_FLAG_IS_SET(gst_sample_get_buffer(sample), GST_BUFFER_FLAG_DELTA_UNIT);
    if (sample) gst_sample_unref(sample);
    gst_object_unref(sink);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    return keyframe;
}

void recordsAndDecodes(const Codec& codec) {
    if (!available(codec)) return;
    StreamRig rig;
    QTemporaryDir directory;
    auto* button = recordButton(rig, directory.path());
    CHECK(waitForVideo(rig, codec));
    button->click();
    CHECK(button->isChecked());
    QTest::qWait(900);
    button->click();
    CHECK(test::pumpUntil([&] { return !button->isChecked() && files(directory).size() == 1; }, 5000));
    const QString path = directory.filePath(files(directory).front());
    CHECK(decodedFrames(path) > 0);
    CHECK(startsWithKeyframe(path, codec));
    rig.window.video()->stopVideo();
}

}  // namespace

TEST_CASE(h264RecordingDecodesAndStartsAtAKeyframe) { recordsAndDecodes(kH264); }
TEST_CASE(h265RecordingDecodesAndStartsAtAKeyframe) { recordsAndDecodes(kH265); }

TEST_CASE(noVideoReportsAnErrorAndUnchecksTheButton) {
    StreamRig rig;
    QTemporaryDir directory;
    auto* button = recordButton(rig, directory.path());
    button->click();
    CHECK(!button->isChecked());
    auto* messages = rig.window.findChild<QPlainTextEdit*>("messages");
    CHECK(test::pumpUntil([&] { return messages->toPlainText().contains("chưa có video để ghi"); }));
    CHECK(files(directory).empty());
}

TEST_CASE(unwritableFolderReportsErrorWhilePreviewKeepsRunning) {
    if (!available(kH264)) return;
    StreamRig rig;
    QTemporaryDir directory;
    const QString blocker = directory.filePath("khong-phai-thu-muc");
    QFile file(blocker);
    CHECK(file.open(QIODevice::WriteOnly));
    file.write("x");
    file.close();
    auto* button = recordButton(rig, blocker);
    CHECK(waitForVideo(rig, kH264));
    button->click();
    CHECK(test::pumpUntil([&] { return !button->isChecked(); }, 3000));
    auto* messages = rig.window.findChild<QPlainTextEdit*>("messages");
    CHECK(test::pumpUntil([&] {
        const QString text = messages->toPlainText();
        return text.contains("ghi stream:") || text.contains("ghi stream dừng:");
    }));
    CHECK(rig.window.video()->pipeline()->isRunning());
    CHECK(test::pumpUntil([&] { return !rig.window.video()->frameSize().isEmpty(); }));
    rig.window.video()->stopVideo();
}

TEST_CASE(videoStoppingMidRecordingFinalisesAndUnchecks) {
    if (!available(kH264)) return;
    StreamRig rig;
    QTemporaryDir directory;
    auto* button = recordButton(rig, directory.path());
    CHECK(waitForVideo(rig, kH264));
    QSignalSpy stopped(rig.window.video()->pipeline(), &VideoPipeline::recordingStopped);
    button->click();
    QTest::qWait(500);
    rig.window.video()->stopVideo();
    CHECK(test::pumpUntil([&] { return !button->isChecked() && stopped.count() == 1; }, 5000));
    CHECK_EQ(files(directory).size(), 1);
    CHECK(decodedFrames(directory.filePath(files(directory).front())) > 0);
}

TEST_CASE(twoRecordingsCreateTwoPlayableFiles) {
    if (!available(kH264)) return;
    StreamRig rig;
    QTemporaryDir directory;
    auto* button = recordButton(rig, directory.path());
    CHECK(waitForVideo(rig, kH264));
    for (int i = 0; i < 2; ++i) {
        button->click();
        QTest::qWait(550);
        button->click();
        CHECK(test::pumpUntil([&] { return !button->isChecked() && files(directory).size() == i + 1; }, 5000));
    }
    CHECK_EQ(files(directory).size(), 2);
    for (const QString& name : files(directory)) CHECK(decodedFrames(directory.filePath(name)) > 0);
    rig.window.video()->stopVideo();
}
