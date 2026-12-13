// Bảng màu, kiểu nút và icon dùng chung của GUI.
#pragma once

#include <QIcon>

class QApplication;

namespace theme {

constexpr auto kBackground = "#2F3133";
constexpr auto kCard = "#393A3C";
constexpr auto kDivider = "#45505E";
constexpr auto kButton = "#4F6887";
constexpr auto kAccent = "#F47120";
constexpr auto kText = "#F5F7F8";
constexpr auto kMuted = "#8A8F94";
constexpr auto kGood = "#A6B34A";
constexpr auto kDanger = "#EF5350";

enum class Glyph { Gimbal, View, Zoom, Palette, Thermal, Pad, Focus, Camera, Snapshot, RecordOn, RecordOff, SdCard, Sliders, Link };

// Vẽ bằng QPainter để không phải kèm file ảnh theo gói cài.
QIcon icon(Glyph glyph);

void apply(QApplication& application);

}  // namespace theme
