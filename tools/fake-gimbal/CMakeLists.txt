add_library(fake-gimbal-lib STATIC fake_gimbal.cpp fake_model.cpp)
target_include_directories(fake-gimbal-lib PUBLIC .)
target_link_libraries(fake-gimbal-lib PUBLIC topotek::topotek)

add_executable(fake-gimbal main.cpp)
target_link_libraries(fake-gimbal PRIVATE fake-gimbal-lib)
