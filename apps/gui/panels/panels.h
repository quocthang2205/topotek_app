// Mỗi hàm dựng một tab. Panel thuộc về widget cha mà tab được gắn vào.
#pragma once

class GimbalController;
class VideoWidget;
class QWidget;

QWidget* makeGimbalPanel(GimbalController* controller);
QWidget* makeLensPanel(GimbalController* controller);
QWidget* makeImagePanel(GimbalController* controller);
QWidget* makeCapturePanel(GimbalController* controller);
QWidget* makeThermalLaserPanel(GimbalController* controller, VideoWidget* video);
QWidget* makeNavPanel(GimbalController* controller);
QWidget* makeDiagnosticsPanel(GimbalController* controller);
