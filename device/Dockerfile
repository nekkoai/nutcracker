FROM ghcr.io/nekkoai/et-gnu-toolchain:0.1.0

# Install build dependencies
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-suggests \
    build-essential \
    cmake \
    ninja-build \
    git \
    python3 \
    python3-pip \
    make \
    pkg-config \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace

ENV DEV_COMPILER=gcc8.2
ENV TOOLCHAIN_ROOT=/opt/toolchain/gnu
ENV RISCV_TOOLCHAIN_PREFIX=${TOOLCHAIN_ROOT}/bin/riscv64-unknown-elf-
ENV ET_SDK_HOME=/opt/nekko/device

# Common CMake variables for all device packages
ENV CMAKE_TOOLCHAIN_FILE=/opt/nekko/device/share/cmake/riscv-toolchain.cmake
ENV CMAKE_INSTALL_PREFIX=/opt/nekko/device
ENV CMAKE_PREFIX_PATH="/opt/nekko/device"
ENV CMAKE_BUILD_TYPE=MinSizeRel

# Copy RISC-V toolchain file to conventional location
COPY riscv-toolchain.cmake /opt/nekko/device/share/cmake/riscv-toolchain.cmake

# Build et-trace (dependency for et-common-libs)
COPY et-trace et-trace
RUN cd et-trace && \
    rm -rf build && mkdir build && cd build && \
    cmake .. -DCMAKE_TOOLCHAIN_FILE= -DCMAKE_INSTALL_PREFIX=/opt/nekko/device && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build etsoc_hal (dependency for et-common-libs)
# First decompress the files
COPY etsoc_hal etsoc_hal
RUN cd etsoc_hal && \
    bunzip2 include/hwinc/dwc_pcie4_phy_x4_ns.h.bz2 include/hwinc/sp_spio_regbus.h.bz2

RUN cd etsoc_hal && \
    rm -rf build && mkdir build && cd build && \
    cmake .. \
        -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} \
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX} \
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH} \
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build et-common-libs
COPY et-common-libs et-common-libs
RUN cd et-common-libs && \
    rm -rf build && mkdir build && cd build && \
    cmake .. \
        -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} \
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX} \
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH} \
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build dnn-library (device-side DNN kernels)
# Problematic -Werror flags have been removed from CMakeLists.txt for cross-compilation compatibility
COPY dnn-library dnn-library
RUN cd dnn-library && \
    rm -rf build && mkdir build && cd build && \
    cmake .. \
        -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} \
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX} \
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH} \
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} \
        -DENABLE_WARNINGS_AS_ERRORS=OFF && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build GP-SDK device library (contains etsoc_crt0, etgcc, etm, libcpp_throw_stub, libc_stub, libautogen)
# This provides the runtime libraries that GP-SDK kernels link against
COPY gp-sdk gp-sdk
RUN cd gp-sdk/device && \
    rm -rf build && mkdir build && cd build && \
    cmake .. \
        -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} \
        -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX} \
        -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH} \
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} \
        -DBUILD_TESTS=OFF \
        -DBUILD_DOCS=OFF && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Default command
CMD ["/bin/bash"]
