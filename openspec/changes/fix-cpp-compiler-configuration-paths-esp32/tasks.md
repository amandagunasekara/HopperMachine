# Tasks

## 1. Configure VS Code IntelliSense

- [ ] 1.1 Update the VS Code C/C++ configuration to use the active PlatformIO ESP32-S3 environment instead of hardcoded checkout or user-profile paths; regenerate or refresh the configuration and verify its compiler resolves to the ESP32-S3 toolchain.

## 2. Verify the project configuration

- [ ] 2.1 Check that editor include/compiler configuration is sourced from the active PlatformIO environment and contains no stale paths from another checkout or user profile.
- [ ] 2.2 Build the firmware with `pio run -e esp32-s3-devkitc-1` and verify the existing build target and configuration remain unchanged.
