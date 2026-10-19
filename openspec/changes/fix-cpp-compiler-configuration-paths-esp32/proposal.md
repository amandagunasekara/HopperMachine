# Proposal

## Why

The VS Code C/C++ configuration contains absolute paths into one developer's PlatformIO package cache and checkout, so compiler and IntelliSense configuration can fail when those paths do not match the active environment. Correcting the path source for the ESP32-S3 toolchain will make editor diagnostics use the project’s actual PlatformIO setup.

## What Changes

- Correct the C++ compiler configuration path for the ESP32-S3 PlatformIO environment.
- Ensure include and toolchain paths are derived from the active project/PlatformIO setup rather than tied to one machine's absolute checkout and user profile.
- Preserve the existing PlatformIO build configuration and avoid hand-maintaining generated IntelliSense data.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

None. This is a tooling configuration change and does not alter firmware behavior or user-facing requirements. The change opts out of behavior specs with `skip_specs: true`.

## Impact

- `.vscode/c_cpp_properties.json` and the PlatformIO configuration used to generate or provide C/C++ IntelliSense settings.
- No firmware APIs, dependencies, or runtime behavior are expected to change.
