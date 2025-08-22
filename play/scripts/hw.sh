#!/bin/bash

# Script to run docker image with ET-SoC hardware access
# Usage: ./hw.sh <docker-image> [models-dir] [command]

set -e

# Check if image argument is provided
if [ $# -eq 0 ]; then
    echo "ERROR: Docker image name required"
    echo ""
    echo "Usage: $0 <docker-image> [models-dir] [command]"
    echo ""
    echo "Examples:"
    echo "  $0 llamaplay:latest"
    echo "  $0 llamaplay:latest /home/vidas/src/models"
    echo "  $0 llamaplay:latest /home/vidas/src/models ./scripts/test-llama.sh"
    echo ""
    exit 1
fi

DOCKER_IMAGE="$1"
MODELS_DIR="$2"
CMD="$3"

echo "Opening interactive shell with ET-SoC hardware access..."
echo "Using image: $DOCKER_IMAGE"

if [ ! -e /dev/et0_mgmt ] || [ ! -e /dev/et0_ops ]; then
    echo "ERROR: ET-SoC device files not found. Need /dev/et0_mgmt and /dev/et0_ops"
    exit 1
fi

# Check if the image exists
if ! docker image inspect "$DOCKER_IMAGE" >/dev/null 2>&1; then
    echo "ERROR: Docker image '$DOCKER_IMAGE' not found"
    exit 1
fi

DOCKER_CMD="docker run -it --rm \
    --privileged \
    --security-opt=seccomp:unconfined \
    --device=/dev/et0_mgmt:/dev/et0_mgmt \
    --device=/dev/et0_ops:/dev/et0_ops"

if [ -n "$MODELS_DIR" ] && [ -d "$MODELS_DIR" ]; then
    DOCKER_CMD="$DOCKER_CMD -v $MODELS_DIR:/models:ro"
elif [ -n "$MODELS_DIR" ]; then
    echo "WARNING: Models directory '$MODELS_DIR' does not exist"
fi

# Always mount logs directory
LOGS_DIR="$(pwd)/logs"
mkdir -p "$LOGS_DIR"
DOCKER_CMD="$DOCKER_CMD -v $LOGS_DIR:/logs"

DOCKER_CMD="$DOCKER_CMD $DOCKER_IMAGE"

if [ -n "$CMD" ]; then
    DOCKER_CMD="$DOCKER_CMD $CMD"
fi

exec $DOCKER_CMD
