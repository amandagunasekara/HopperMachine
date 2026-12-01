# Proposal

## Why

The operator sets the cycle time (`CYCLE TIME` in the OLED menu), but the status screen doesn't show how much of the current cycle is left. The existing `COOK:` countdown on the progress row never appears, because the machine never enters the `COOKING_WAIT` state. Even if it did, it would only cover the final dwell, not the whole cycle.

## What Changes

- Add a `CYCLE:` row to the main OLED status screen, directly above `SEN1`. It counts down the whole cycle window in seconds and shows the configured cycle length, for example `CYCLE: 12s / 15s`.
- The countdown starts when the lid closes, which is where the cycle window begins. It covers the temperature check, pour, spread, and dwell.
- The countdown freezes while production is paused and continues from the same value on resume.
- Outside an active cycle window, the row shows `CYCLE: --`.
- Shift the sensor, banner, and fault rows down to make room. The footer stays where it is.

## Capabilities

### New Capabilities
- `oled-cycle-countdown`: Live countdown of the active production cycle window on the OLED status screen.

### Modified Capabilities

## Impact

- `include/shared.h`: cycle-window fields in `SharedData`.
- `include/cycle_countdown.h` (new): a pure helper that computes the remaining and displayed seconds.
- `src/machine_task.cpp`: publish window start and length, and pause time inside the window. Clear the window when it ends, restarts, or stops.
- `src/display_task.cpp`: the new status row and the shifted row layout.
- `test/test_cycle_countdown/`: unit tests for the helper.
