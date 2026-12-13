// Cửa sổ chính. Không tự kết nối hay gửi gì: người dùng bấm Kết nối.
#pragma once

#include <QMainWindow>

#include "gimbal-controller.h"
#include "video-widget.h"

class QLineEdit;
class QTabWidget;
class QToolButton;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void shutdown();  // dừng chuyển động, ngắt kết nối, tắt video; gọi nhiều lần được
    GimbalController* controller() { return controller_; }
    VideoWidget* video() { return video_; }
    QTabWidget* tabs() { return tabs_; }
    void setAdvancedVisible(bool visible);  // ngăn chứa các tab đầy đủ
    void setThermalFeatures(bool on);       // phần nhiệt, laser, bảng màu, PiP

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    QWidget* buildVideoArea();
    void startVideo(int stream);
    void openAdvanced(const QString& title);

    GimbalController* controller_;
    VideoWidget* video_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QLineEdit* ip_ = nullptr;
    QWidget* drawer_ = nullptr;
    QToolButton* advanced_ = nullptr;
};
