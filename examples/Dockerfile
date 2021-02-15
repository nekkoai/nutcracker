FROM ubuntu:22.04

# Install build dependencies and all system packages needed by host dependencies
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-suggests \
    build-essential \
    cmake \
    ninja-build \
    git \
    python3 \
    python3-pip \
    make \
    pkg-config \
    libgtest-dev \
    libgmock-dev \
    doxygen \
    libgoogle-glog-dev \
    libunwind-dev \
    liblz4-dev \
    lz4 \
    libboost-all-dev \
    libevent-dev \
    libssl-dev \
    libdouble-conversion-dev \
    libfmt-dev \
    libjemalloc-dev \
    libzstd-dev \
    libbz2-dev \
    libsnappy-dev \
    libsodium-dev \
    cereal \
    libcereal-dev \
    libcap-dev \
    libfftw3-dev \
    nlohmann-json3-dev \
    && rm -rf /var/lib/apt/lists/*

# Set working directory
WORKDIR /workspace

# Set environment variables
ENV DEV_COMPILER=gcc8.2
ENV TOOLCHAIN_ROOT=/opt/toolchain/gnu
ENV RISCV_TOOLCHAIN_PREFIX=${TOOLCHAIN_ROOT}/bin/riscv64-unknown-elf-
ENV PATH=${TOOLCHAIN_ROOT}/bin:${PATH}
# Copy host libraries from host image
COPY --from=et-runtime-dev:latest /opt/nekko/host/ /opt/nekko/host/

# Copy device libraries and toolchain from device image
COPY --from=et-kernel-dev:latest /opt/nekko/device/ /opt/nekko/device/
COPY --from=et-kernel-dev:latest /opt/toolchain/ /opt/toolchain/

# Create CMake config files for system packages
RUN mkdir -p /usr/lib/x86_64-linux-gnu/cmake/cereal && \
    echo 'set(cereal_FOUND TRUE)' > /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo 'set(cereal_INCLUDE_DIRS /usr/include)' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo 'if(NOT TARGET cereal::cereal)' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo '  add_library(cereal::cereal INTERFACE IMPORTED)' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo '  set_target_properties(cereal::cereal PROPERTIES' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo '    INTERFACE_INCLUDE_DIRECTORIES "/usr/include")' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo 'endif()' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake

RUN mkdir -p /usr/lib/x86_64-linux-gnu/cmake/glog && \
    echo 'set(glog_FOUND TRUE)' > /usr/lib/x86_64-linux-gnu/cmake/glog/glog-config.cmake && \
    echo 'if(NOT TARGET glog::glog)' >> /usr/lib/x86_64-linux-gnu/cmake/glog/glog-config.cmake && \
    echo '  add_library(glog::glog SHARED IMPORTED)' >> /usr/lib/x86_64-linux-gnu/cmake/glog/glog-config.cmake && \
    echo '  set_target_properties(glog::glog PROPERTIES' >> /usr/lib/x86_64-linux-gnu/cmake/glog/glog-config.cmake && \
    echo '    IMPORTED_LOCATION "/usr/lib/x86_64-linux-gnu/libglog.so.0"' >> /usr/lib/x86_64-linux-gnu/cmake/glog/glog-config.cmake && \
    echo '    INTERFACE_INCLUDE_DIRECTORIES "/usr/include")' >> /usr/lib/x86_64-linux-gnu/cmake/glog/glog-config.cmake && \
    echo 'endif()' >> /usr/lib/x86_64-linux-gnu/cmake/glog/glog-config.cmake

RUN mkdir -p /usr/local/lib/cmake/libcap && \
    echo 'set(libcap_FOUND TRUE)' > /usr/local/lib/cmake/libcap/libcap-config.cmake && \
    echo 'if(NOT TARGET libcap::libcap)' >> /usr/local/lib/cmake/libcap/libcap-config.cmake && \
    echo '  add_library(libcap::libcap SHARED IMPORTED)' >> /usr/local/lib/cmake/libcap/libcap-config.cmake && \
    echo '  set_target_properties(libcap::libcap PROPERTIES' >> /usr/local/lib/cmake/libcap/libcap-config.cmake && \
    echo '    IMPORTED_LOCATION "/lib/x86_64-linux-gnu/libcap.so.2"' >> /usr/local/lib/cmake/libcap/libcap-config.cmake && \
    echo '    INTERFACE_INCLUDE_DIRECTORIES "/usr/include")' >> /usr/local/lib/cmake/libcap/libcap-config.cmake && \
    echo 'endif()' >> /usr/local/lib/cmake/libcap/libcap-config.cmake

# Create FindFFTW3f.cmake module for system package
RUN mkdir -p /usr/local/share/cmake-3.22/Modules && \
    { \
        echo 'include(FindPackageHandleStandardArgs)'; \
        echo ''; \
        echo 'find_path(FFTW3f_INCLUDE_DIR fftw3.h)'; \
        echo 'find_library(FFTW3f_LIBRARY NAMES libfftw3f.so fftw3f)'; \
        echo ''; \
        echo 'find_package_handle_standard_args(FFTW3f DEFAULT_MSG FFTW3f_INCLUDE_DIR FFTW3f_LIBRARY)'; \
        echo ''; \
        echo 'if(FFTW3f_FOUND)'; \
        echo '    mark_as_advanced(FFTW3f_INCLUDE_DIR FFTW3f_LIBRARY)'; \
        echo '    set(FFTW3f_LIBRARIES ${FFTW3f_LIBRARY})'; \
        echo '    set(FFTW3f_INCLUDE_DIRS ${FFTW3f_INCLUDE_DIR})'; \
        echo ''; \
        echo '    if(NOT TARGET FFTW3::fftw3f)'; \
        echo '        add_library(FFTW3::fftw3f UNKNOWN IMPORTED GLOBAL)'; \
        echo '        target_include_directories(FFTW3::fftw3f INTERFACE ${FFTW3f_INCLUDE_DIR})'; \
        echo '        set_target_properties(FFTW3::fftw3f PROPERTIES IMPORTED_LOCATION ${FFTW3f_LIBRARY})'; \
        echo '    endif()'; \
        echo 'endif()'; \
    } > /usr/local/share/cmake-3.22/Modules/FindFFTW3f.cmake

# Create host toolchain file
RUN mkdir -p /opt/nekko/host/.builds/host && { \
    echo '# Host toolchain (native compilation)'; \
    echo 'set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "")'; \
    echo 'set(CMAKE_PREFIX_PATH "/opt/nekko/host;/usr;/usr/local" CACHE STRING "")'; \
} > /opt/nekko/host/.builds/host/conan_toolchain.cmake

# Copy example kernels and build them
COPY kernels/ kernels/
RUN mkdir -p kernels/build && \
    cd kernels/build && \
    cmake .. \
        -DCMAKE_TOOLCHAIN_FILE=/opt/nekko/device/share/cmake/riscv-toolchain.cmake \
        -DCMAKE_PREFIX_PATH="/opt/nekko/device" \
        -Dgp-sdk_DIR="/opt/nekko/device/share/gp-sdk/cmake" \
        -DADDRESS:STRING=0x8005801000 \
        -DCMAKE_BUILD_TYPE=Release \
        -GNinja && \
    ninja all

# Copy example launchers and build them (depends on kernel build for generated headers)
COPY launchers/ launchers/
RUN mkdir -p launchers/build && \
    cd launchers/build && \
    cmake .. \
        -DCMAKE_TOOLCHAIN_FILE=/opt/nekko/host/.builds/host/conan_toolchain.cmake \
        -DCMAKE_PREFIX_PATH="/opt/nekko/host;/usr;/usr/local" \
        -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_MODULE_PATH=/opt/nekko/host/share/cmake-3.22/Modules \
        -GNinja && \
    ninja all

# Default command
CMD ["/bin/bash"]