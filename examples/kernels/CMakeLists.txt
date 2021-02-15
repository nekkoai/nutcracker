#------------------------------------------------------------------------------
# Copyright (C) 2022, Esperanto Technologies Inc.
# The copyright to the computer program(s) herein is the
# property of Esperanto Technologies, Inc. All Rights Reserved.
# The program(s) may be used and/or copied only with
# the written permission of Esperanto Technologies and
# in accordance with the terms and conditions stipulated in the
# agreement/contract under which the program(s) have been supplied.
#------------------------------------------------------------------------------

cmake_minimum_required(VERSION 3.20)

project(gp-sdk-examples-kernels VERSION 1.6.0 LANGUAGES C CXX ASM)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 17)

# Use installed GP-SDK package with clean modern CMake approach
find_package(gp-sdk REQUIRED)
find_package(dnnLibrary)

gp_sdk_add_kernel(print.elf SOURCES print/print.cc)

gp_sdk_add_kernel(print2.elf SOURCES print2/print2.cc)

gp_sdk_add_kernel(add_vector.elf SOURCES add_vector/add_vector.cc)

gp_sdk_add_kernel(echo.elf SOURCES echo/echo.cc)

gp_sdk_add_kernel(simple_echo.elf SOURCES simple_echo/simple_echo.cc)

gp_sdk_add_kernel(bss.elf SOURCES kernelLaunch/resetBSS.cc)

gp_sdk_add_kernel(data.elf SOURCES kernelLaunch/resetData.cc)

gp_sdk_add_kernel(hang.elf SOURCES hang/hang.cc)

gp_sdk_add_kernel(exception.elf SOURCES exception/exception.cc)

gp_sdk_add_kernel(exception4bt.elf SOURCES exception/exception4bt.cc)

gp_sdk_add_kernel(saxpy_scalar.elf SOURCES saxpy/saxpy.cpp)
target_include_directories(saxpy_scalar.elf INTERFACE .)

gp_sdk_add_kernel(saxpy_vector.elf SOURCES saxpy/saxpy.cpp)
target_include_directories(saxpy_vector.elf INTERFACE .)
target_compile_definitions(saxpy_vector.elf PRIVATE "-DSAXPY_VECTOR")

gp_sdk_add_kernel(saxpy_intrinsics.elf SOURCES saxpy/saxpy_intrinsics.cpp)
target_include_directories(saxpy_intrinsics.elf INTERFACE .)

gp_sdk_add_kernel(saxpy_profiling.elf SOURCES saxpy/saxpy_profiling.cpp)
target_include_directories(saxpy_profiling.elf INTERFACE .)

gp_sdk_add_kernel(sdot_scalar.elf SOURCES sdot/sdot.cpp)
target_include_directories(sdot_scalar.elf INTERFACE .)

gp_sdk_add_kernel(sdot_vector.elf SOURCES sdot/sdot.cpp)
target_include_directories(sdot_vector.elf INTERFACE .)
target_compile_definitions(sdot_vector.elf PRIVATE "-DSDOT_VECTOR")

if(dnnLibrary_FOUND)
  gp_sdk_add_kernel(fftKernel.elf SOURCES fftKernel/src/fft_entry.cc)
  target_link_libraries(fftKernel.elf dnnLibrary::dnn_lib)
  target_include_directories(fftKernel.elf PUBLIC 
    fftKernel/include
    /opt/nekko/device/include/gp-sdk/libautogen
  )
  target_compile_definitions(fftKernel.elf PRIVATE "-DGPSDK")
  # Also need to apply same to debug target
  target_link_libraries(fftKernel.elf_dbg dnnLibrary::dnn_lib)
  target_include_directories(fftKernel.elf_dbg PUBLIC 
    fftKernel/include
    /opt/nekko/device/include/gp-sdk/libautogen
  )
  target_compile_definitions(fftKernel.elf_dbg PRIVATE "-DGPSDK")
endif()

gp_sdk_add_kernel(syncDeviceBasic.elf SOURCES barrier/syncDeviceBasic.cpp)

gp_sdk_add_kernel(syncMinion.elf SOURCES barrier/syncMinion.cpp)

gp_sdk_add_kernel(syncAll.elf SOURCES barrier/syncAll.cpp)

gp_sdk_add_kernel(syncShire2EP.elf SOURCES barrier/syncShire2EP.cpp)

gp_sdk_add_kernel(txfma.elf SOURCES txfma/txfma.cpp)
target_include_directories(txfma.elf INTERFACE .)

gp_sdk_add_kernel(oneTrapOnSync.elf SOURCES trapping/oneTrapOnSync.cpp)

gp_sdk_add_kernel(busy10sec.elf SOURCES busy10sec/busy10sec.cc)

gp_sdk_add_kernel(check_pmc.elf SOURCES check_pmc/check_pmc.cc)

gp_sdk_add_kernel(fnodiv.elf SOURCES softfloat/fnodiv.cpp)

gp_sdk_add_kernel(c_constructors.elf SOURCES linker/c_constructors.cc)

gp_sdk_add_kernel(cpp_constructors.elf SOURCES linker/cpp_constructors.cc)

gp_sdk_add_kernel(gp.elf SOURCES linker/gp.cc)

gp_sdk_add_kernel(c_tls.elf SOURCES linker/c_tls.cc)

gp_sdk_add_kernel(cpp_tls.elf SOURCES linker/cpp_tls.cc)

gp_sdk_add_kernel(external_tls.elf SOURCES linker/external_tls_def.cc linker/external_tls_decl.cc)

gp_sdk_add_kernel(profiling_simple.elf SOURCES profiling/profiling_simple.cc)

gp_sdk_add_kernel(profiling_stress.elf SOURCES profiling/profiling_stress.cc)

gp_sdk_add_kernel(cacheops_flush.elf SOURCES cacheops/flush.cc)

if(dnnLibrary_FOUND)
  gp_sdk_add_kernel(autogen_matmul.elf SOURCES autogenMatmul/autogen_matmul.cpp)
  target_link_libraries(autogen_matmul.elf gp-sdk::matmul_f32_1024_512_512)
  # Also link to debug target
  target_link_libraries(autogen_matmul.elf_dbg gp-sdk::matmul_f32_1024_512_512)
endif()

gp_sdk_add_kernel(fail_abort.elf SOURCES fail/fail_abort.cc)

gp_sdk_add_kernel(fail_assert.elf SOURCES fail/fail_assert.cc)

gp_sdk_add_kernel(variableStrings.elf SOURCES variableStrings/variableStrings.cc)

gp_sdk_add_kernel(sysemu_fatal.elf SOURCES sysemu_fatal/sysemu_fatal.cc)

gp_sdk_add_kernel(tracing_factorial.elf SOURCES tracing/tracing_factorial.cc)

gp_sdk_add_kernel(tracing_busywait.elf SOURCES tracing/tracing_busywait.cc)

gp_sdk_add_kernel(user_defined_stack.elf SOURCES custom_stack/user_defined_stack.cc)

gp_sdk_add_kernel(hang4bt.elf SOURCES hang/hang4bt.cc)

if($ENV{DEV_COMPILER} MATCHES "clang11")
  gp_sdk_add_kernel(exhaustive_cast.elf SOURCES exhaustive_cast/exhaustive_cast.cpp)
endif()

# Minimal probe kernel without GP-SDK dependencies
add_subdirectory(probe_env_minimal)