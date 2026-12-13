cmake_minimum_required(VERSION 3.16)
project(topotek_gimbal VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

add_compile_options(-Wall -Wextra -Wpedantic -Wshadow)

# Ví dụ: -DTOPOTEK_SANITIZE=address,undefined hoặc -DTOPOTEK_SANITIZE=thread
set(TOPOTEK_SANITIZE "" CACHE STRING "Value passed to -fsanitize=")
if(TOPOTEK_SANITIZE)
  add_compile_options(-fsanitize=${TOPOTEK_SANITIZE} -fno-omit-frame-pointer -fno-sanitize-recover=all)
  add_link_options(-fsanitize=${TOPOTEK_SANITIZE})
endif()

add_subdirectory(libs/topotek)
add_subdirectory(tools/fake-gimbal)

# Ứng dụng được cắm vào khi thư mục của nó có CMakeLists.txt
foreach(app cli gui)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/apps/${app}/CMakeLists.txt")
    add_subdirectory(apps/${app})
  endif()
endforeach()

include(cmake/packaging.cmake)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
