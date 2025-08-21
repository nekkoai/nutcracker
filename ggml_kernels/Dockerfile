# Multi-stage build for GGML kernels
# Stage 1: Build kernels using et-kernel-dev
FROM et-kernel-dev:latest AS builder

WORKDIR /workspace

COPY src/ src/
COPY CMakeLists.txt .

RUN mkdir -p build && cd build && \
    cmake .. \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/opt/nekko/ggml \
        -DADDRESS:STRING=0x8005801000 && \
    make -j$(nproc) && \
    mkdir -p /tmp/install/opt/nekko/ggml/kernels && \
    make install DESTDIR=/tmp/install

# Stage 2: Minimal runtime image with only compiled kernels
FROM scratch

COPY --from=builder /tmp/install/opt/nekko/ggml/kernels/ /opt/nekko/ggml/kernels/
