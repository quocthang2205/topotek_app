find_package(Threads REQUIRED)

if(NOT UNIX)
  message(FATAL_ERROR "Only the POSIX transports exist for now")
endif()

add_library(topotek STATIC
  src/packet.cpp
  src/codec.cpp
  src/codec_nav.cpp
  src/limits.cpp
  src/udp_transport_posix.cpp
  src/stream_framer.cpp
  src/serial_transport_posix.cpp
  src/gimbal.cpp
  src/gimbal_io.cpp
  src/packet_log_queue.cpp
  src/gimbal_request.cpp
  src/gimbal_motion.cpp
  src/gimbal_tracking.cpp
  src/gimbal_goto_wait.cpp
  src/gimbal_bench.cpp
  src/gimbal_lens.cpp
  src/gimbal_image.cpp
  src/gimbal_sensors.cpp
  src/gimbal_nav.cpp
  src/gimbal_info.cpp
  src/selftest.cpp)
add_library(topotek::topotek ALIAS topotek)
target_include_directories(topotek PUBLIC include PRIVATE src)
target_link_libraries(topotek PUBLIC Threads::Threads)
