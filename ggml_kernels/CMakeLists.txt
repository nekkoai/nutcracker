cmake_minimum_required(VERSION 3.20)

project(ggml-kernels VERSION 1.0.0 LANGUAGES C CXX ASM)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 17)

find_package(gp-sdk REQUIRED)

# Add GGML compute kernels using GP-SDK function
gp_sdk_add_kernel(mul_f32.elf SOURCES src/mul_f32.cc)
target_include_directories(mul_f32.elf INTERFACE .)
