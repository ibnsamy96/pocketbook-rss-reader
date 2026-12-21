# PocketBook RSS Reader

A simple, native RSS/Atom news reader for the PocketBook 632 (Touch HD 3, firmware 6.x),
built with the official PocketBook SDK (InkView, C). Full Arabic support (shaping, RTL, bidi),
Arabic or English interface, offline reading.

> Work in progress. Install and usage instructions will be completed with the first release.

## Building

Requirements (host): Linux, `podman`, `cmake`, a C compiler.

1. Get the PocketBook SDK (B288 platform, firmware 6.x):
   ```sh
   git clone --depth 1 --branch 6.5 --filter=blob:none --sparse \
       https://github.com/pocketbook/SDK_6.3.0.git ~/pocketbook-sdk/sdk-6.5
   cd ~/pocketbook-sdk/sdk-6.5 && git sparse-checkout set SDK-B288
   ```
2. Build the device app (runs the SDK compiler inside an Ubuntu 22.04 container,
   because the SDK's host binaries need libraries newer distros no longer ship):
   ```sh
   scripts/build-device.sh
   ```
   Output: `build-arm/rssreader.app`.
