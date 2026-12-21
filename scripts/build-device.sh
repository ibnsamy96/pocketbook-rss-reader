#!/bin/sh
# Cross-compile rssreader.app for the PocketBook (B288) inside the build container.
# Usage: scripts/build-device.sh            (SDK at ~/pocketbook-sdk/sdk-6.5/SDK-B288)
#        PB_SDK=/path/to/SDK-B288 scripts/build-device.sh
set -e
cd "$(dirname "$0")/.."
PB_SDK="${PB_SDK:-$HOME/pocketbook-sdk/sdk-6.5/SDK-B288}"
IMAGE=pbrss-build

if ! podman image exists "$IMAGE"; then
    podman build -t "$IMAGE" -f docker/Containerfile docker
fi

podman run --rm --userns=keep-id \
    -v "$PWD":/src:Z -v "$PB_SDK":/sdk:ro,Z \
    "$IMAGE" sh -c '
        cmake -S . -B build-arm -DCMAKE_TOOLCHAIN_FILE=cmake/pocketbook-b288.cmake -DPB_SDK=/sdk >/dev/null &&
        cmake --build build-arm -j"$(nproc)"'

echo "Built: build-arm/rssreader.app"
