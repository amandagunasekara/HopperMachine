# Tasks

## 1. Fresh Station 1 reference on every preheat start

- [x] 1.1 Route ordinary initial preheating through fresh notch acquisition; remove the already-active-level shortcut for assigning P0.
- [x] 1.2 Ensure P0 is not published and no pan temperature is measured until the carousel stops at a fresh notch edge and the active sensor passes stationary debounce; retain bounded failure and cooperative control handling.
- [x] 1.3 Add or update focused host-side tests for initial sensor-active/sensor-inactive acquisition decisions and for rejecting an unstable notch before P0 assignment.
- [ ] 1.4 Build the ESP32-S3 firmware and run the available host tests.

## 2. Hardware verification

- [ ] 2.1 With the machine empty, start from a cold boot while the notch sensor is initially active; verify it moves off the existing signal, stops at a fresh notch edge, validates while stationary, and only then publishes P0 and begins its dwell.
- [ ] 2.2 Repeat cold-start validation when the notch sensor is initially inactive; verify P0 remains unassigned until the fresh notch passes stationary validation.
- [ ] 2.3 Verify a missing or unstable notch prevents P0 measurement and does not enter production; verify pause, emergency stop, and post-maintenance preheat restart still behave correctly.
