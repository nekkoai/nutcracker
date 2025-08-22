# Default values
GGML_REPO ?= ../ggml
LLAMACPP_REPO ?= ../llama.cpp
GGML_BRANCH ?= et-poc-mul-kernel
LLAMACPP_BRANCH ?= b6073
RUNTIME_CONTAINER ?= et-runtime-dev
IMAGE_NAME ?= llamaplay
IMAGE_TAG ?= latest
MODELS_DIR ?= ~/src/models
LOGS_DIR ?= $(PWD)/logs

.PHONY: build run clean help

# Build the Docker image
build:
	docker build \
		--build-context ggml=$(GGML_REPO) \
		--build-context llamacpp=$(LLAMACPP_REPO) \
		--build-arg RUNTIME_CONTAINER=$(RUNTIME_CONTAINER) \
		-t $(IMAGE_NAME):$(IMAGE_TAG) \
		.

# Run the container interactively with ET-SoC hardware access (no models)
hw-no-models:
	./scripts/hw.sh $(IMAGE_NAME):$(IMAGE_TAG)

# Run with models directory mounted
hw:
	./scripts/hw.sh $(IMAGE_NAME):$(IMAGE_TAG) $(MODELS_DIR)

# Run test with default model
test:
	./scripts/hw.sh $(IMAGE_NAME):$(IMAGE_TAG) $(MODELS_DIR) ./scripts/test-llama.sh

# Run container without hardware (software only)
sw:
	mkdir -p $(LOGS_DIR)
	docker run -it --rm -v $(MODELS_DIR):/models:ro -v $(LOGS_DIR):/logs $(IMAGE_NAME):$(IMAGE_TAG)

# Clean up Docker images and build cache
clean:
	docker rmi $(IMAGE_NAME):$(IMAGE_TAG) || true
	docker system prune -f

# Show help
help:
	@echo "Usage:"
	@echo "  make build                    Build with default repositories"
	@echo "  make build GGML_REPO=<uri>    Build with custom GGML repository"
	@echo "  make build LLAMACPP_REPO=<uri> Build with custom LLaMA.cpp repository"
	@echo "  make build RUNTIME_CONTAINER=<name> Build with different runtime base"
	@echo "  make hw                       Run container with ET-SoC hardware access + models"
	@echo "  make hw-no-models             Run container with ET-SoC hardware access (no models)"
	@echo "  make test                     Run test script with default model"
	@echo "  make sw                       Run container without hardware (software only)"
	@echo "  make clean                    Clean up Docker images"
	@echo ""
	@echo "Examples:"
	@echo "  make hw MODELS_DIR=/path/to/models"
	@echo "  make test MODELS_DIR=/path/to/models"
	@echo ""
	@echo "Variables:"
	@echo "  MODELS_DIR=<path>            Models directory (default: $(MODELS_DIR))"
	@echo "  LOGS_DIR=<path>              Logs directory (default: $(LOGS_DIR))"
