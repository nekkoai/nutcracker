.PHONY: help build ggml-kernels ggml-kernels-bm ggml-kernels-bm-tools hardware-shell ggml-test-shell

# Default target
help:
	@echo "Makefile Targets:"
	@echo ""
	@echo "  build                Build Docker images"
	@echo "  ggml-kernels         Build GGML compute kernels image"
	@echo "  ggml-kernels-bm      Build GGML bare metal kernels image"
	@echo "  ggml-kernels-bm-tools Build GGML bare metal kernels with test tools"
	@echo "  hardware-shell       Run et-kernel-examples image with hardware access"
	@echo "  ggml-test-shell      Run GGML kernel test tools with hardware access"

# Build Docker images
build:
	@echo "1. Building host image (ETRT and host dependencies)..."
	cd host && docker build -t et-runtime-dev:latest .
	@echo "2. Building device image (GP-SDK device library and dependencies)..."
	cd device && docker build -t et-kernel-dev:latest .
	@echo "3. Building examples image (kernels and launchers)..."
	cd examples && docker build -t et-kernel-examples:latest .
	@echo "All images built successfully!"
	@echo "- et-runtime-dev:latest - Host libraries (ETRT, etc.)"
	@echo "- et-kernel-dev:latest - Device libraries (GP-SDK device libs, etc.)"
	@echo "- et-kernel-examples:latest - Final image with launchers and kernels"

# Build GGML compute kernels
ggml-kernels: build
	@echo "Building GGML compute kernels..."
	cd ggml_kernels && docker build -t et-ggml-kernels:latest .
	@echo "GGML kernels built successfully!"
	@echo "- et-ggml-kernels:latest - GGML compute kernels for ET hardware"

# Build GGML bare metal kernels (no GP-SDK dependencies)
ggml-kernels-bm: build
	@echo "Building GGML bare metal kernels..."
	cd ggml_kernels-bm && docker build -t et-ggml-kernels-bm:latest .
	@echo "GGML bare metal kernels built successfully!"
	@echo "- et-ggml-kernels-bm:latest - GGML bare metal kernels for ET hardware"

# Build GGML bare metal kernels with test tools
ggml-kernels-bm-tools: ggml-kernels-bm
	@echo "Building GGML bare metal kernels with test tools..."
	cd ggml_kernels-bm && docker build -f Dockerfile.tools -t et-ggml-kernels-bm-tools:latest .
	@echo "GGML bare metal kernels with tools built successfully!"
	@echo "- et-ggml-kernels-bm-tools:latest - GGML kernels + test launchers"

# Open shell with hardware access for debugging
hardware-shell:
	@echo "Opening interactive shell with ET-SoC hardware access..."
	@if [ ! -e /dev/et0_mgmt ] || [ ! -e /dev/et0_ops ]; then \
		echo "ERROR: ET-SoC device files not found. Need /dev/et0_mgmt and /dev/et0_ops"; \
		exit 1; \
	fi
	@docker run -it --rm \
		--privileged \
		--security-opt=seccomp:unconfined \
		--device=/dev/et0_mgmt:/dev/et0_mgmt \
		--device=/dev/et0_ops:/dev/et0_ops \
		et-kernel-examples:latest

# Open shell with GGML kernel test tools and hardware access
ggml-test-shell: ggml-kernels-bm-tools
	@echo "Opening GGML kernel test shell with ET-SoC hardware access..."
	@if [ ! -e /dev/et0_mgmt ] || [ ! -e /dev/et0_ops ]; then \
		echo "ERROR: ET-SoC device files not found. Need /dev/et0_mgmt and /dev/et0_ops"; \
		exit 1; \
	fi
	@docker run -it --rm \
		--privileged \
		--security-opt=seccomp:unconfined \
		--device=/dev/et0_mgmt:/dev/et0_mgmt \
		--device=/dev/et0_ops:/dev/et0_ops \
		et-ggml-kernels-bm-tools:latest
