# Design

## Context

See proposal.md for motivation. The project builds the `esp32-s3-devkitc-1` environment with PlatformIO in [platformio.ini](../../../platformio.ini). The checked-in VS Code C/C++ properties file is explicitly marked auto-generated, but contains absolute paths to both the checkout and the user's PlatformIO package cache.

## Goals / Non-Goals

**Goals:**

- Keep the ESP32-S3 PlatformIO environment as the source of compiler and framework settings used by editor tooling.
- Avoid maintaining machine-specific compiler and include paths as project configuration.

**Non-Goals:**

- Change the PlatformIO build toolchain, firmware compiler flags, or runtime behavior.
- Change the target board or framework.

## Decisions

- Use PlatformIO-provided project configuration for VS Code C/C++ IntelliSense rather than manually maintaining resolved package-cache paths. The compiler must continue to match the ESP32-S3 toolchain selected by the existing PlatformIO environment.
  - **Alternative considered:** Replace the current paths with another developer-specific absolute path. This would leave the same portability problem and the file's auto-generated warning indicates it is not a durable source of configuration.
- Preserve `platformio.ini` as the authoritative build configuration and regenerate or refresh editor configuration from that environment after the editor integration is corrected.
  - **Alternative considered:** Change firmware build settings solely to influence editor IntelliSense. That risks altering actual builds without being necessary to solve an editor configuration issue.

## Risks / Trade-offs

- [PlatformIO editor integration is unavailable or does not refresh configuration] → Validate compiler resolution and editor configuration with the `esp32-s3-devkitc-1` environment; report missing PlatformIO prerequisites instead of retaining stale paths.
- [Generated editor configuration may still contain resolved absolute paths] → Ensure project-controlled configuration uses PlatformIO's active environment rather than committing paths specific to this checkout or user profile.

## Migration Plan

Update the VS Code/PlatformIO integration, refresh the C/C++ configuration from the existing environment, and verify that the resolved compiler is the ESP32-S3 compiler. Roll back only the editor-configuration changes if the refresh breaks IntelliSense; the firmware build configuration remains unchanged.
