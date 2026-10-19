# Tasks

## 1. Spread-Axis Reference

- [x] 1.1 Implement a tracked spread-reference state and a stop-aware CCW recovery operation that clears an initially active sensor, seeks a fresh activation within one revolution, advances 200 steps past it, and only then marks the nozzle referenced; verify the firmware build succeeds.
- [ ] 1.2 Add and run host tests for known/unknown reference state, both sensor start states, one-revolution timeout, and interruption; verify all focused tests pass.

## 2. Maintenance Safety Interlock

- [x] 2.1 Verify the lid-open position before spread-axis motion, raise the lid when needed, then verify or recover the nozzle reference before allowing carousel movement; verify the firmware build succeeds and setup-gate tests assert the required order.
- [x] 2.2 On lid or spread-reference failure, report the reason, inhibit carousel motion, keep suspended production paused, and block joystick UP until a later successful safety setup; verify the firmware build succeeds.
- [x] 2.3 Preserve the established spread reference across maintenance cycles and override exit so hopper-making restart at station moving starts the next pour from that reference; verify the firmware build succeeds.

## 3. Integration Verification

- [x] 3.1 Build the ESP32-S3 firmware; verify the PlatformIO firmware build succeeds.
- [ ] 3.2 On hardware, verify lid clearance, sensor-clear-then-fresh-edge referencing, the 200-step CCW final offset, no carousel motion on setup failure, blocked resume after failure, and correct nozzle position at the first pour after maintenance.
