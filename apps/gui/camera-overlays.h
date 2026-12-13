// Hai bảng của camera: lấy nét và chỉnh ảnh.
#pragma once

#include "panels/panel-base.h"

PanelBase* makeFocusOverlay(GimbalController* controller);
PanelBase* makeCameraOverlay(GimbalController* controller);
