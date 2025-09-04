cmake_minimum_required(VERSION 3.5)

project(ggml-kernels-bm-tools VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)

message(STATUS "Build type: " ${CMAKE_BUILD_TYPE})

# Find required packages (same as examples/launchers)
find_package(deviceApi REQUIRED)
find_package(deviceLayer REQUIRED) 
find_package(runtime REQUIRED)
find_package(esperantoTrace REQUIRED)

# Build test launchers
add_executable(test_mul_mat_q8_0_f32 test_mul_mat_q8_0_f32_launcher.cc)
target_link_libraries(test_mul_mat_q8_0_f32 
  PRIVATE
    deviceLayer::deviceLayer
    runtime::etrt
)

# Set rpath for runtime library loading
set_target_properties(test_mul_mat_q8_0_f32 PROPERTIES
  BUILD_RPATH_USE_ORIGIN TRUE
  BUILD_RPATH "\$ORIGIN/../lib"
)

message(STATUS "GGML kernel test launchers configured")