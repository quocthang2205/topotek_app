#include "stream-record-button.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTimer>
#include <QVariant>
#include <memory>

namespace {

constexpr int kRefreshMs = 500;

struct Recording {
    QString path;
    QElapsedTimer since;
};

// Nút có thuộc tính recordFolder thì ghi vào đó (test dùng để không đụng thư mục của người dùng).
QString newPath(const QAbstractButton* button) {
    QString folder = button->property("recordFolder").toString();
    if (folder.isEmpty()) {
        folder = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/topotek";
    }
    QDir().mkpath(folder);
    // Có mili giây: hai lần ghi trong cùng một giây không được ghi đè lên nhau.
    return folder + "/stream-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") + ".mkv";
}

QString megabytes(const QString& path) {
    return QString::number(QFileInfo(path).size() / 1e6, 'f', 1) + " MB";
}

}  // namespace

void installStreamRecord(QAbstractButton* button, VideoPipeline* pipeline, GimbalController* controller) {
    auto recording = std::make_shared<Recording>();
    auto* refresh = new QTimer(button);
    refresh->setInterval(kRefreshMs);
    const QString idle = button->text();
    QObject::connect(refresh, &QTimer::timeout, button, [recording, button] {
        button->setText(QString("● %1 s, %2").arg(recording->since.elapsed() / 1000)
                            .arg(megabytes(recording->path)));
    });
    QObject::connect(button, &QAbstractButton::toggled, button, [=](bool on) {
        if (!on) {
            pipeline->stopRecording();
            return;
        }
        const QString path = newPath(button);
        const QString error = pipeline->startRecording(path);
        if (!error.isEmpty()) {
            controller->postMessage("ghi stream: " + error);
            button->setChecked(false);
            return;
        }
        recording->path = path;
        recording->since.start();
        button->setText("● 0 s");
        refresh->start();
        controller->postMessage("ghi stream vào " + path);
    });
    // Phát cả khi video đứt giữa chừng, nên nút không bao giờ báo đang ghi trong khi file đã đóng.
    QObject::connect(pipeline, &VideoPipeline::recordingStopped, button, [=](const QString& problem) {
        refresh->stop();
        button->setText(idle);
        const QString summary = QString("%1 (%2)").arg(recording->path, megabytes(recording->path));
        controller->postMessage(problem.isEmpty() ? "đã ghi xong stream: " + summary
                                                  : "ghi stream dừng: " + problem + ". File: " + summary);
        button->setChecked(false);
    });
}
