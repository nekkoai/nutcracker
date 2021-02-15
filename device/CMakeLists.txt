cmake_minimum_required(VERSION 3.20)

# This is an experimental attempt to build the whole device side
# stack in a single step.

project(et-device-packages VERSION 1.6.0 LANGUAGES C CXX ASM)

# Set environment variables for consistent builds
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Configure common build settings
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE MinSizeRel)
endif()

if(NOT CMAKE_INSTALL_PREFIX)
    set(CMAKE_INSTALL_PREFIX "/opt/nekko/device")
endif()

# Ensure CMAKE_PREFIX_PATH includes our install prefix
list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_INSTALL_PREFIX}")

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)

# Set toolchain environment variables
set(DEV_COMPILER "gcc8.2")
set(TOOLCHAIN_ROOT "/opt/toolchain/gnu")
set(RISCV_TOOLCHAIN_PREFIX "${TOOLCHAIN_ROOT}/bin/riscv64-unknown-elf-")
set(ET_SDK_HOME "${CMAKE_INSTALL_PREFIX}")

# Configure compiler settings for RISC-V cross-compilation
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(STATUS "Configuring Device build for clang Compiler..")
    string(APPEND CMAKE_ASM_FLAGS " ${CMAKE_C_FLAGS}")
else()
    message(STATUS "Configuring Device build for gcc Compiler..")
endif()

# Create installation directories
install(DIRECTORY DESTINATION "${CMAKE_INSTALL_PREFIX}/include")
install(DIRECTORY DESTINATION "${CMAKE_INSTALL_PREFIX}/lib")
install(DIRECTORY DESTINATION "${CMAKE_INSTALL_PREFIX}/share")

# Use ExternalProject for proper dependency management
include(ExternalProject)

#
# Build packages in dependency order using ExternalProject_Add
#

# 1. et-trace (header-only library - build with native compiler)
ExternalProject_Add(et-trace-ext
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/et-trace"
    CMAKE_ARGS
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
        -DCMAKE_TOOLCHAIN_FILE=
    BUILD_ALWAYS OFF
    INSTALL_DIR ${CMAKE_INSTALL_PREFIX}
    LOG_CONFIGURE ON
    LOG_BUILD ON
    LOG_INSTALL ON
)

# 2. etsoc_hal (dependency for et-common-libs)  
ExternalProject_Add(etsoc_hal-ext
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/etsoc_hal"
    CMAKE_ARGS
        -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
    DEPENDS et-trace-ext
    BUILD_ALWAYS OFF
    INSTALL_DIR ${CMAKE_INSTALL_PREFIX}
    LOG_CONFIGURE ON
    LOG_BUILD ON
    LOG_INSTALL ON
)

# 3. et-common-libs (depends on etsoc_hal and et-trace)
ExternalProject_Add(et-common-libs-ext
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/et-common-libs"
    CMAKE_ARGS
        -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
    DEPENDS et-trace-ext etsoc_hal-ext
    BUILD_ALWAYS OFF
    INSTALL_DIR ${CMAKE_INSTALL_PREFIX}
    LOG_CONFIGURE ON
    LOG_BUILD ON
    LOG_INSTALL ON
)

# 4. dnn-library (device-side DNN kernels)
ExternalProject_Add(dnn-library-ext
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dnn-library"
    CMAKE_ARGS
        -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
        -DENABLE_WARNINGS_AS_ERRORS=OFF
    DEPENDS et-common-libs-ext
    BUILD_ALWAYS OFF
    INSTALL_DIR ${CMAKE_INSTALL_PREFIX}
    LOG_CONFIGURE ON
    LOG_BUILD ON
    LOG_INSTALL ON
)

# 5. gp-sdk device library (contains etsoc_crt0, etgcc, etm, libcpp_throw_stub, libc_stub, libautogen)
ExternalProject_Add(gp-sdk-ext
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/gp-sdk/device"
    CMAKE_ARGS
        -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
        -DBUILD_TESTS=OFF
        -DBUILD_DOCS=OFF
    DEPENDS et-common-libs-ext dnn-library-ext
    BUILD_ALWAYS OFF
    INSTALL_DIR ${CMAKE_INSTALL_PREFIX}
    LOG_CONFIGURE ON
    LOG_BUILD ON
    LOG_INSTALL ON
)

# Create a meta-target that depends on all packages
add_custom_target(device-packages ALL
    DEPENDS et-trace-ext etsoc_hal-ext et-common-libs-ext dnn-library-ext gp-sdk-ext
)

# Install the RISC-V toolchain file for use by examples and other projects
install(FILES riscv-toolchain.cmake
    DESTINATION share/cmake
    COMPONENT development
)

# Create a meta-package config file that finds all sub-packages
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/et-device-packages-config.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/et-device-packages-config.cmake"
    @ONLY
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/et-device-packages-config.cmake"
    DESTINATION share/cmake
    COMPONENT development
)
