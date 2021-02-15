#!/bin/bash

# Script to run docker image with ET-SoC hardware access
# Modeled after the hardware-shell make target
# Usage: ./hw.sh <docker-image>

set -e

# Check if image argument is provided
if [ $# -eq 0 ]; then
    echo "ERROR: Docker image name required"
    echo ""
    echo "Usage: $0 <docker-image>"
    echo ""
    echo "Examples:"
    echo "  $0 et-kernel-examples:latest"
    echo ""
    exit 1
fi

DOCKER_IMAGE="$1"

echo "Opening interactive shell with ET-SoC hardware access..."
echo "Using image: $DOCKER_IMAGE"

# Check for required ET-SoC device files
if [ ! -e /dev/et0_mgmt ] || [ ! -e /dev/et0_ops ]; then
    echo "ERROR: ET-SoC device files not found. Need /dev/et0_mgmt and /dev/et0_ops"
    exit 1
fi

# Check if the image exists
if ! docker image inspect "$DOCKER_IMAGE" >/dev/null 2>&1; then
    echo "ERROR: Docker image '$DOCKER_IMAGE' not found"
    exit 1
fi

# Run with hardware access (same as make hardware-shell)
exec docker run -it --rm \
    --privileged \
    --security-opt=seccomp:unconfined \
    --device=/dev/et0_mgmt:/dev/et0_mgmt \
    --device=/dev/et0_ops:/dev/et0_ops \
    "$DOCKER_IMAGE"
