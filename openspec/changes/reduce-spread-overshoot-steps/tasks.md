# Tasks

## 1. Constants and Call Sites

- [x] 1.1 In `include/shared.h`, replace `SPREAD_OVERSHOOT_STEPS = 200` with `SPREAD_CW_STOP_STEPS = 20` and `SPREAD_CCW_STOP_STEPS = 100`. Verify no remaining reference to `SPREAD_OVERSHOOT_STEPS` with a grep over `src/`, `include/`, and `test/`.
- [x] 1.2 In `src/machine_task.cpp`:
  - use `SPREAD_CW_STOP_STEPS` for the CW pour-pass target (`pos + …`) in `handleSpreadMoving()`
  - use `SPREAD_CCW_STOP_STEPS` for the CCW return-pass target (`pos − …`) and for `referenceSpreadNozzle()`'s `referenceTarget`
  - update the `[Maintenance Setup] ... CCW offset %ld` log to print the CCW constant

  Verify the ESP32-S3 firmware builds with no new warnings.

## 2. Verification

- [ ] 2.1 Run the full native test suite on CI or an allowed machine, and run `openspec validate reduce-spread-overshoot-steps --strict`. Resolve any failures.
- [ ] 2.2 Flash to COM7 under supervised, safe conditions with no batter. Run at least two production pours and one paused-production maintenance setup, and verify:
  - the CW pass stops visibly closer to the sensor than before
  - the CCW return leaves the nozzle at the same rest position after a pour and after a maintenance reference
  - the next CW pass still detects the sensor once, with no immediate false trigger at the start
