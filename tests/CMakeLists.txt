add_library(test-support STATIC test_main.cpp)
target_include_directories(test-support PUBLIC .)
target_link_libraries(test-support PUBLIC fake-gimbal-lib topotek::topotek)

foreach(name
    test_packet
    test_codec
    test_limits
    test_commands_gimbal
    test_commands_lens_image
    test_commands_sensors_nav
    test_gimbal
    test_gimbal_safety
    test_goto_wait
    test_gimbal_cancel
    test_udp
    test_real_replies
    test_reply_matching
    test_stop_paths
    test_tracking
    test_stream_framer
    test_serial)
  add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE test-support)
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES TIMEOUT 120)
endforeach()
target_compile_definitions(test_real_replies PRIVATE TOPOTEK_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

# Test CLI chạy topotek-cli như tiến trình con, chỉ trỏ vào 127.0.0.1.
if(TARGET topotek-cli)
  foreach(name test_cli_commands test_cli_safety test_cli_output test_cli_serial test_cli_stop_paths
               test_cli_lens_image)
    add_executable(${name} ${name}.cpp ${PROJECT_SOURCE_DIR}/apps/cli/output.cpp)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/apps/cli)
    target_link_libraries(${name} PRIVATE test-support)
    target_compile_definitions(${name} PRIVATE TOPOTEK_CLI_PATH="$<TARGET_FILE:topotek-cli>")
    add_dependencies(${name} topotek-cli)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 180 ENVIRONMENT "KHT_IP=127.0.0.1")
  endforeach()
endif()

add_test(NAME fake_gimbal_rejects_bad_argument COMMAND fake-gimbal --bogus)
set_tests_properties(fake_gimbal_rejects_bad_argument PROPERTIES WILL_FAIL TRUE TIMEOUT 10)

# Test GUI chạy trên platform offscreen, chỉ nói chuyện với 127.0.0.1.
if(TARGET topotek-gui-lib)
  find_package(QT NAMES Qt6 Qt5 QUIET COMPONENTS Widgets)
  find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS Widgets Test)
  if(NOT Qt${QT_VERSION_MAJOR}Test_FOUND)
    message(STATUS "GUI tests skipped: Qt Test not found")
    return()
  endif()
  foreach(name test_gui_hold test_gui_safety test_gui_panels test_gui_video test_gui_serial test_gui_stop
               test_gui_rtsp test_gui_layout test_gui_joystick
               test_gui_autoconnect test_gui_touch_move test_gui_tracking test_gui_stream_record
               test_target_tracker test_track_control test_track_math test_track_estimator test_track_closed_loop)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE test-support topotek-gui-lib Qt${QT_VERSION_MAJOR}::Test)
    if(name STREQUAL "test_gui_stream_record")
      target_link_libraries(${name} PRIVATE PkgConfig::GST)
    endif()
    add_test(NAME ${name} COMMAND ${name})
    # LSAN_OPTIONS chỉ có tác dụng khi build với sanitizer; dấu nháy vì đường dẫn có thể chứa dấu cách.
    set_tests_properties(${name} PROPERTIES TIMEOUT 180 ENVIRONMENT
      "QT_QPA_PLATFORM=offscreen;LSAN_OPTIONS=suppressions='${CMAKE_CURRENT_SOURCE_DIR}/lsan-qt-offscreen.supp'")
    # Qt và GStreamer của hệ thống không được instrument nên TSan không thấy khóa bên trong chúng và báo
    # race giả ở mọi điểm chuyển luồng. Tắt hẳn (ctest liệt kê "Not Run") thay vì suppress rộng.
    if(TOPOTEK_SANITIZE MATCHES "thread")
      set_tests_properties(${name} PROPERTIES DISABLED TRUE)
    endif()
  endforeach()
endif()
