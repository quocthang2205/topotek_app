// Tab Diagnostics: info, read, raw, bench, selftest, thống kê và log gói.
#include <QFile>
#include <QPlainTextEdit>
#include <memory>

#include "panel-base.h"
#include "panels.h"
#include "topotek/selftest.h"

namespace {

using topotek::Gimbal;

QString optionalText(const std::optional<double>& value) {
    return value ? QString::number(*value, 'f', 2) : QString("-");
}

void addQueries(PanelBase* panel) {
    GimbalController* controller = panel->controller();
    auto* info = panel->row("Info");
    panel->button(info, "info", [controller] {
        controller->runAsync("info", [](Gimbal& g) {
            const auto result = g.info();
            QString text;
            for (const auto& [key, data] : result.entries) {
                text += QString::fromStdString(key) + "=" + (data ? QString::fromStdString(*data) : "-") + "  ";
            }
            const auto mb = [](const std::optional<int>& v) { return v ? QString::number(*v) : QString("-"); };
            return text + "sd_free_mb=" + mb(result.sd.freeMb) + "  sd_total_mb=" + mb(result.sd.totalMb);
        });
    });
    panel->button(info, "selftest", [controller] {
        int failed = 0;
        for (const auto& result : topotek::runSelfTest()) {
            failed += result.passed ? 0 : 1;
        }
        controller->postMessage(failed == 0 ? "selftest: ALL PASSED" : QString("selftest: %1 FAILED").arg(failed));
    }, "So vector mẫu, không gửi gì.");

    auto* read = panel->row("read");
    auto* dst = panel->combo(read, "dst", {"M", "D", "E", "G"});
    auto* id = panel->edit(read, "ID");
    id->setMaxLength(3);
    auto* data = panel->edit(read, "data", "00");
    panel->button(read, "Đọc ID", [=] {
        const char to = dst->currentText().at(0).toLatin1();
        const std::string key = id->text().toStdString();
        const std::string value = data->text().toStdString();
        controller->runAsync("read", [=](Gimbal& g) {
            const auto reply = g.read(to, key, value);
            return reply ? QString::fromStdString(*reply) : QString("không có phản hồi");
        });
    });
    auto* raw = panel->row("raw");
    auto* text = panel->edit(raw, "sau #TPP (serial: #TPU)");
    panel->button(raw, "Gửi raw", [controller, text] {
        const std::string value = text->text().toStdString();
        controller->send("raw", [value](Gimbal& g) { return g.raw(value); });
    }, "Gửi gì cũng được, kể cả lệnh chuyển động hay laser; ứng dụng không tự dừng.");
}

void addBench(PanelBase* panel) {
    auto* row = panel->row("Bench");
    auto* count = panel->spin(row, "số đích", 1, 1000, 6);
    auto* speed = panel->spin(row, "tốc độ", 1, 99, 30);
    GimbalController* controller = panel->controller();
    panel->button(row, "Chạy bench", [controller, count, speed] {
        topotek::BenchOptions options;
        options.count = count->value();
        options.wait.move.speed = speed->value();
        options.wait.expectedEpoch = controller->motionEpoch();  // STOP bấm sau lúc này sẽ hủy bench
        controller->runAsync("bench", [controller, options](Gimbal& g) {
            const auto summary = g.bench(options, [controller](const topotek::BenchRow& r) {
                controller->postMessage(QString("bench đích (%1,%2): sai yaw %3 pitch %4, %5 s").arg(r.targetYaw)
                    .arg(r.targetPitch).arg(optionalText(r.yawError), optionalText(r.pitchError))
                    .arg(r.seconds, 0, 'f', 1));
            });
            return QString("%1%2/%3 tới đích, yaw mean %4 max %5, pitch mean %6 max %7")
                .arg(summary.aborted ? "BỊ DỪNG, " : "").arg(summary.reached).arg(summary.rows.size())
                .arg(optionalText(summary.yawMean), optionalText(summary.yawMax),
                     optionalText(summary.pitchMean), optionalText(summary.pitchMax));
        });
    }, "Gimbal chuyển động qua nhiều đích, về home trước và sau. STOP để hủy.");
}

void addLog(PanelBase* panel) {
    GimbalController* controller = panel->controller();
    auto* stats = panel->text();
    QObject::connect(controller, &GimbalController::tick, stats, [controller, stats] {
        const auto value = controller->stats();
        stats->setText(QString("nhận %1, lặp %2, hỏng %3, ERE %4, gửi lỗi %5").arg(value.received)
            .arg(value.duplicates).arg(value.rejected).arg(value.errorReplies).arg(value.sendFailures));
    });
    auto* options = panel->row("Log gói");
    auto* show = new QCheckBox("hiện");
    auto* save = new QCheckBox("ghi nối vào file");
    options->addWidget(show);
    options->addWidget(save);
    auto* path = panel->edit(options, {}, "packets.log");
    auto* view = new QPlainTextEdit;
    view->setReadOnly(true);
    view->setMaximumBlockCount(2000);
    panel->row()->addWidget(view);

    auto file = std::make_shared<QFile>();
    QObject::connect(save, &QCheckBox::toggled, view, [controller, save, path, file](bool on) {
        file->close();
        path->setEnabled(!on);
        file->setFileName(path->text());
        if (on && !file->open(QIODevice::Append | QIODevice::Text)) {
            controller->postMessage("không mở được file log: " + file->errorString());
            save->setChecked(false);
        }
    });
    QObject::connect(controller, &GimbalController::packetLogged, view,
                     [controller, show, save, view, file](const QString& line) {
        if (show->isChecked()) {
            view->appendPlainText(line);
        }
        if (file->isOpen() && (file->write(line.toUtf8() + '\n') < 0 || !file->flush())) {
            controller->postMessage("ghi file log lỗi, đã tắt ghi: " + file->errorString());
            save->setChecked(false);
        }
    });
}

}  // namespace

QWidget* makeDiagnosticsPanel(GimbalController* controller) {
    auto* panel = new PanelBase(controller);
    addQueries(panel);
    addBench(panel);
    addLog(panel);
    panel->finish();
    return panel;
}
