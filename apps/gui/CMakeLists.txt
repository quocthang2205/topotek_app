# GUI là phần tùy chọn: thiếu Qt hoặc GStreamer thì bỏ qua, thư viện và CLI vẫn build.
find_package(QT NAMES Qt6 Qt5 QUIET COMPONENTS Widgets)
if(QT_FOUND)
  find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS Widgets)
endif()
find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
  pkg_check_modules(GST QUIET IMPORTED_TARGET GLOBAL
    gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0 gstreamer-rtsp-1.0)
endif()
if(NOT QT_FOUND OR NOT Qt${QT_VERSION_MAJOR}Widgets_FOUND OR NOT GST_FOUND)
  message(STATUS "topotek-gui skipped: needs Qt Widgets (5.15 or 6) and GStreamer "
                 "(gstreamer-1.0, gstreamer-app-1.0, gstreamer-video-1.0, gstreamer-rtsp-1.0)")
  return()
endif()

add_library(topotek-gui-lib STATIC
  gimbal-controller.cpp
  hold-button.cpp
  video-pipeline.cpp
  rtsp-setup-url.cpp
  video-widget.cpp
  main-window.cpp
  connection-bar.cpp
  auto-connect.cpp
  touch-move.cpp
  track-target.cpp
  track-engine.cpp
  track-control.cpp
  track-estimator.cpp
  track-session.cpp
  target-tracker.cpp
  stream-recorder.cpp
  stream-record-button.cpp
  theme.cpp
  top-bar.cpp
  record-bar.cpp
  control-bar.cpp
  camera-overlays.cpp
  joystick.cpp
  signal-watcher.cpp
  panels/panel-base.cpp
  panels/gimbal-panel.cpp
  panels/lens-panel.cpp
  panels/image-panel.cpp
  panels/capture-panel.cpp
  panels/thermal-laser-panel.cpp
  panels/nav-panel.cpp
  panels/diagnostics-panel.cpp)
set_target_properties(topotek-gui-lib PROPERTIES AUTOMOC ON)
target_include_directories(topotek-gui-lib PUBLIC .)
target_link_libraries(topotek-gui-lib
  PUBLIC topotek::topotek Qt${QT_VERSION_MAJOR}::Widgets
  PRIVATE PkgConfig::GST)

# Bám mục tiêu cần OpenCV có module tracking (contrib). Thiếu thì app vẫn chạy, chỉ khóa nút đó.
find_package(OpenCV QUIET COMPONENTS core imgproc photo video tracking)
if(OpenCV_FOUND)
  target_sources(topotek-gui-lib PRIVATE view-search.cpp osd-text.cpp)
  target_compile_definitions(topotek-gui-lib PRIVATE TOPOTEK_HAS_OPENCV)
  target_link_libraries(topotek-gui-lib PRIVATE opencv_core opencv_imgproc opencv_photo opencv_video opencv_tracking)
else()
  message(STATUS "topotek-gui: target tracking disabled, needs OpenCV with the tracking module")
endif()

add_executable(topotek-gui main.cpp)
target_link_libraries(topotek-gui PRIVATE topotek-gui-lib)
