# Tasks

## 1. Status-screen joystick gesture

- [x] 1.1 Add a hardware-independent helper and tests for calibrated physical RIGHT polarity, horizontal gesture independence from Y-axis direction, and one request per gesture until neutral.
- [x] 1.2 Update STATUS-screen handling to issue one latched maintenance request for physical RIGHT, report accepted/queue failure, and retain diagnostic X/center values; preserve existing idle local-order, pause/resume, cleaning, and menu behavior.

## 2. Paused production overrides

- [x] 2.1 While production is paused at an existing checkpoint, dispatch queued cleaning/maintenance commands within the pause wait without losing the active order.
- [x] 2.2 Make DOWN during cleaning/maintenance stop its outputs and motion, exit the override, and return to the still-pending production pause; ignore UP until override exit.
- [x] 2.3 Keep paused-production maintenance cycling until DOWN without a fixed station-count limit; on a later UP, restart preheating from its beginning and stop at a fresh notch edge for stationary debounce before assigning P0, or restart hopper-making at station moving. Preserve order identity, target, and delivered progress, and never restore carousel position with a backward move.
- [ ] 2.4 Run the available host tests; build the ESP32-S3 firmware.

## 3. Hardware verification

- [ ] 3.1 Verify on hardware that a physical RIGHT gesture on STATUS starts maintenance while idle, is not repeated while held, and produces the expected request diagnostics.
- [ ] 3.2 During an active order, pause in preheating and hopper-making, start cleaning or maintenance, and verify order identity, target, and completed progress remain unchanged before phase-specific restart.
- [ ] 3.3 Verify paused maintenance runs until DOWN without stopping at a fixed station count or reversing; then confirm preheating stops at and remains on a fresh notch edge through stationary debounce before assigning P0, hopper-making restarts at station moving, delivered progress is preserved, and emergency stop remains unchanged.
