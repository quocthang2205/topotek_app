#include "track-engine.h"

#include <QMetaObject>

TrackEngine::TrackEngine(QObject* parent) : QObject(parent), worker_(new QObject) {
    worker_->moveToThread(&thread_);
    connect(&thread_, &QThread::finished, worker_, &QObject::deleteLater);
    thread_.start();
}

TrackEngine::~TrackEngine() {
    thread_.quit();
    thread_.wait();
}

void TrackEngine::begin(const QImage& frame, const QPointF& centre, double size) {
    cancel();
    busy_ = true;
    QMetaObject::invokeMethod(worker_, [this, frame, centre, size, id = generation_] {
        const QString problem = tracker_.start(frame, centre, size);
        QMetaObject::invokeMethod(this, [this, problem, id] {
            if (id != generation_) {
                return;
            }
            busy_ = false;
            active_ = problem.isEmpty();
            emit began(problem);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void TrackEngine::submit(const QImage& frame, double arrived) {
    if (!active_ || busy_) {
        return;
    }
    busy_ = true;
    QMetaObject::invokeMethod(worker_, [this, frame, arrived, id = generation_] {
        const TargetTracker::Result result = tracker_.update(frame);
        QMetaObject::invokeMethod(this, [this, result, arrived, id] {
            if (id != generation_) {
                return;
            }
            busy_ = false;
            emit updated(result, arrived);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void TrackEngine::cancel() {
    ++generation_;
    active_ = false;
    busy_ = false;
}
