# Tasks

## 1. Countdown Model

- [x] 1.1 Add `include/cycle_countdown.h` with `remainingMs()` (pause-aware, wrap-safe) and `displaySeconds()` (round up), with unit tests in `test/test_cycle_countdown/` covering: start, mid-window, end/overrun, completed and ongoing pauses, no window, and `millis()` wraparound.
- [x] 1.2 Add cycle-window fields to `SharedData` and initialize them with the rest of the shared telemetry.

## 2. Machine Task Publishing

- [x] 2.1 Publish window start and length when the cycle window begins; clear the window at the top of each inner-loop iteration, when the dwell completes, and after the inner loop exits.
- [x] 2.2 In the pause loop, record an ongoing pause while a window is active and add its duration to the window's paused time on resume.

## 3. OLED Status Row

- [x] 3.1 Draw `CYCLE: Ns / Ms` (or `CYCLE: --`) above SEN1 and shift the SEN1/SEN2/banner/fault rows down without overlapping the footer; update the screen-layout header comment.

## 4. Verification

- [x] 4.1 Build the ESP32-S3 firmware; verify it compiles.
- [ ] 4.2 On hardware, run an order and verify that the countdown starts at the cycle time when the lid closes, counts down through the pour and dwell, freezes during a pause, and shows `--` between windows.
