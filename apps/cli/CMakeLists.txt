add_executable(topotek-cli
  main.cpp
  connection.cpp
  args.cpp
  output.cpp
  interrupt.cpp
  packet-io.cpp
  context.cpp
  commands-motion.cpp
  commands-attitude.cpp
  commands-lens.cpp
  commands-image.cpp
  commands-sensors.cpp
  commands-system.cpp)
target_link_libraries(topotek-cli PRIVATE topotek::topotek)
