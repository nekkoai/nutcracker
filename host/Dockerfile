FROM ubuntu:22.04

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

# Install g3log from source (dependency for common-sw)
RUN git clone https://github.com/KjellKod/g3log.git && \
    cd g3log && \
    mkdir build && cd build && \
    cmake -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX=/opt/nekko/host \
          -DUSE_DYNAMIC_LOGGING_LEVELS=ON \
          -DBUILD_TESTING=OFF \
          -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
          .. && \
    make -j$(nproc) && \
    make install && \
    cd /workspace && rm -rf g3log

# Build gflags from source (needed by esperanto-tools-libs)
RUN git clone https://github.com/gflags/gflags.git --branch v2.2.2 --depth 1 && \
    cd gflags && \
    mkdir build && cd build && \
    cmake .. -DCMAKE_INSTALL_PREFIX=/usr/local -DBUILD_TESTING=OFF -DBUILD_SHARED_LIBS=ON && \
    make -j$(nproc) && \
    make install && \
    cd /workspace && rm -rf gflags && \
    ldconfig

# Build folly from upstream (needed by esperanto-tools-libs)
RUN git clone https://github.com/facebook/folly.git --branch v2022.01.31.00 --depth 1 && \
    cd folly && \
    mkdir _build && cd _build && \
    cmake .. -DBUILD_TESTS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED_LIBS=ON -DCMAKE_INSTALL_PREFIX=/usr/local && \
    make -j$(nproc) && \
    make install && \
    cd /workspace && rm -rf folly && \
    ldconfig

# Create cereal CMake config for system package (before esperanto-tools-libs build)
RUN mkdir -p /usr/lib/x86_64-linux-gnu/cmake/cereal && \
    echo 'set(cereal_FOUND TRUE)' > /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo 'set(cereal_INCLUDE_DIRS /usr/include)' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo 'if(NOT TARGET cereal::cereal)' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo '  add_library(cereal::cereal INTERFACE IMPORTED)' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo '  set_target_properties(cereal::cereal PROPERTIES' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo '    INTERFACE_INCLUDE_DIRECTORIES "/usr/include")' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake && \
    echo 'endif()' >> /usr/lib/x86_64-linux-gnu/cmake/cereal/cereal-config.cmake

# Create libcap CMake config file
RUN mkdir -p /opt/nekko/host/lib/cmake/libcap && \
    echo 'set(libcap_FOUND TRUE)' > /opt/nekko/host/lib/cmake/libcap/libcap-config.cmake && \
    echo 'if(NOT TARGET libcap::libcap)' >> /opt/nekko/host/lib/cmake/libcap/libcap-config.cmake && \
    echo '  add_library(libcap::libcap SHARED IMPORTED)' >> /opt/nekko/host/lib/cmake/libcap/libcap-config.cmake && \
    echo '  set_target_properties(libcap::libcap PROPERTIES' >> /opt/nekko/host/lib/cmake/libcap/libcap-config.cmake && \
    echo '    IMPORTED_LOCATION "/lib/x86_64-linux-gnu/libcap.so.2"' >> /opt/nekko/host/lib/cmake/libcap/libcap-config.cmake && \
    echo '    INTERFACE_INCLUDE_DIRECTORIES "/usr/include")' >> /opt/nekko/host/lib/cmake/libcap/libcap-config.cmake && \
    echo 'endif()' >> /opt/nekko/host/lib/cmake/libcap/libcap-config.cmake

# Build easy_profiler from source (needed by esperanto-tools-libs)
RUN git clone https://github.com/yse/easy_profiler.git --branch v2.1.0 --depth 1 && \
    cd easy_profiler && \
    mkdir build && cd build && \
    cmake -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX=/opt/nekko/host \
          -DBUILD_SHARED_LIBS=ON \
          -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
          .. && \
    make -j$(nproc) && \
    make install && \
    cd /workspace && rm -rf easy_profiler && \
    ldconfig

# Create FindFFTW3f.cmake module for system package
RUN mkdir -p /opt/nekko/host/share/cmake-3.22/Modules && \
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
    } > /opt/nekko/host/share/cmake-3.22/Modules/FindFFTW3f.cmake

# Build and install cmake-modules
COPY cmake-modules cmake-modules
RUN cd cmake-modules && \
    rm -rf build && mkdir build && cd build && \
    cmake .. -DCMAKE_INSTALL_PREFIX=/opt/nekko/host && \
    make install && \
    cd /workspace

# Build et-trace (dependency for et-common-libs)
COPY et-trace et-trace
RUN cd et-trace && \
    rm -rf build && mkdir build && cd build && \
    cmake .. -DCMAKE_INSTALL_PREFIX=/opt/nekko/host && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build device-api (header-only library for host)
COPY device-api device-api
RUN cd device-api && \
    rm -rf build && mkdir build && cd build && \
    cmake .. -DCMAKE_INSTALL_PREFIX=/opt/nekko/host && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build et-driver (provides linuxDriver package for devicelayer)
COPY et-driver et-driver
RUN cd et-driver && \
    rm -rf build && mkdir build && cd build && \
    cmake .. -DCMAKE_INSTALL_PREFIX=/opt/nekko/host && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build elfio (dependency for sw-sysemu/devicelayer)
COPY sw-sysemu sw-sysemu
RUN cd sw-sysemu/elfio && \
    rm -rf build && mkdir build && cd build && \
    cmake .. -DCMAKE_INSTALL_PREFIX=/opt/nekko/host && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build sw-sysemu (system emulator - dependency for devicelayer)
RUN cd sw-sysemu && \
    rm -rf build && mkdir build && cd build && \
    cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/nekko/host && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build common-sw (aka hostUtils - dependency for devicelayer)
COPY common-sw common-sw
RUN cd common-sw && \
    rm -rf build && mkdir build && cd build && \
    cmake .. -DCMAKE_INSTALL_PREFIX=/opt/nekko/host -DCMAKE_PREFIX_PATH="/opt/nekko/host;/usr;/usr/local" && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build devicelayer (host-side device abstraction)
COPY devicelayer devicelayer
RUN cd devicelayer && \
    rm -rf build && mkdir build && cd build && \
    cmake .. -DCMAKE_INSTALL_PREFIX=/opt/nekko/host -DCMAKE_PREFIX_PATH="/opt/nekko/host;/usr;/usr/local" && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Build esperanto-tools-libs (runtime package)
COPY esperanto-tools-libs esperanto-tools-libs
RUN cd esperanto-tools-libs && \
    rm -rf build && mkdir build && cd build && \
    cmake -DBUILD_TOOLS=OFF -DBUILD_TESTS=OFF -DBUILD_DOCS=OFF \
          -DCMAKE_INSTALL_PREFIX=/opt/nekko/host \
          -DCMAKE_PREFIX_PATH="/opt/nekko/host;/usr;/usr/local" .. && \
    make -j$(nproc) && \
    make install && \
    cd /workspace

# Default command
CMD ["/bin/bash"]
