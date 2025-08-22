# Multi-stage build for custom GGML + LLaMA.cpp with custom hardware backend

# Build arguments
ARG GGML_REPO=https://github.com/nekkoai/ggml.git#et
ARG LLAMACPP_REPO=https://github.com/ggml-org/llama.cpp.git#master
ARG RUNTIME_CONTAINER=et-runtime-dev

# Stage 1: Build environment with custom runtime libraries
FROM ${RUNTIME_CONTAINER} AS builder

RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    git \
    pkg-config \
    libcurl4-openssl-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /build

COPY --from=ggml . /build/ggml

WORKDIR /build/ggml
RUN mkdir build && cd build && \
    cmake .. \
    -DCMAKE_BUILD_TYPE=Release \
    -DGGML_ET=ON \
    -DCMAKE_PREFIX_PATH="/opt/nekko/host" \
    -DCMAKE_LIBRARY_PATH="/opt/nekko/host/lib" \
    -DCMAKE_INSTALL_PREFIX=/usr/local && \
    make -j$(nproc) && \
    make install

COPY --from=llamacpp . /build/llama.cpp

WORKDIR /build/llama.cpp
# Fix g3log library path for ggml-et linking
RUN echo "/opt/nekko/host/lib" >> /etc/ld.so.conf && ldconfig

RUN mkdir build && cd build && \
    cmake .. \
    -DCMAKE_BUILD_TYPE=Release \
    -DLLAMA_USE_SYSTEM_GGML=ON \
    -DCMAKE_PREFIX_PATH="/opt/nekko/host;/usr/local" \
    -DCMAKE_INSTALL_PREFIX=/usr/local && \
    make -j$(nproc) llama-cli && \
    cp bin/llama-cli /usr/local/bin/ && \
    cp bin/libllama.so /usr/local/lib/


# Stage 2: Runtime image
FROM ${RUNTIME_CONTAINER} AS runtime

COPY --from=builder /usr/local /usr/local
COPY --from=builder /opt/nekko /opt/nekko

# Copy GGML kernels from separate kernel image
COPY --from=et-ggml-kernels /opt/nekko/ggml/kernels /opt/nekko/ggml/kernels

RUN echo "/opt/nekko/host/lib" >> /etc/ld.so.conf && ldconfig

COPY Makefile /llamaplay/
COPY scripts/ /llamaplay/scripts/

WORKDIR /llamaplay

CMD ["/bin/bash"]
