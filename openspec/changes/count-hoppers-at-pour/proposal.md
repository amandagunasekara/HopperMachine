# Proposal

## Why

The order count goes up only when a hopper arrives at Station 4 for removal. That is three carousel cycles after its batter was poured at Station 1. This causes two problems:
- The OLED and Pi progress lag behind what has actually been made.
- The machine keeps pouring until the target-th hopper reaches removal. The last three pours (hoppers 51–53 of a 50-hopper order) are therefore extra, and they are left on the pans when the order ends and the station queue is cleared.

The operator wants a hopper counted as soon as its pour at Station 1 completes.

## What Changes

- A hopper is counted when its pour at Station 1 completes and is accepted. Pours rejected by the temperature-drop check, and skipped pours, are not counted.
- The OLED progress line and the Pi telemetry `completed` field show this pour count.
- Once the count reaches the order target, the machine stops pouring. It keeps cycling, with the station move, lid, and full cook dwell but no temperature check, batter feed, or spread, until every counted hopper still on the carousel has passed both burners and reached Station 4. Only then does it beep, send `Completed`, and end the order. Exactly the target number is poured, and none are stranded.
- The order-complete beep moves from "the target-th hopper reaches Station 4" to the end of that finishing run, so it sounds once, when the order actually ends.
- The OLED **ORDER COMPLETE** banner shows only after the finishing run ends, not when the count first reaches the target.
- When production restarts after a maintenance or cleaning override, the firmware already clears its in-flight station queue. Counted hoppers that were still in flight are now **subtracted from the count**, so the machine pours replacements and the order still yields the full target. The operator removes or discards the untracked hoppers by hand.
- Unchanged:
  - plain pause/resume, which keeps the queue and the count
  - emergency stop
  - preheat
  - pour validation rules
  - the removal-station queue shift itself

## Capabilities

### New Capabilities

- `order-progress-counting`: when a hopper counts toward the order, when pouring stops, how the order finishes, and what the operator sees.

### Modified Capabilities

- `machine-pause-resume`: in "Joystick starts maintenance and cleaning with resumable production", resuming hopper-making after an override no longer leaves completed progress unchanged. Counted hoppers that were still in flight are un-counted when the queue is cleared.

## Impact

- `src/machine_task.cpp`:
  - `handleSpreadMoving()` counts accepted pours
  - `handleStationStopped()` stops counting at Station 4 and stops beeping there
  - the order loop skips pouring once the count reaches the target, and finishes when the queue is empty
  - `restartHopperMakingIfRequested()` un-counts in-flight hoppers
  - the telemetry functions report the pour count
- `src/display_task.cpp`: the progress line and the ORDER COMPLETE banner.
- `include/shared.h`: field meanings are documented. `completedHoppers` becomes the pour count, and `deliveredHoppers` stays the Station 4 removal count. No new fields are needed.
- A new host-testable helper header `include/order_progress.h`, plus tests.
- **Sequencing:** this change modifies the same `machine-pause-resume` requirement as the active `reduce-spread-overshoot-steps`. Its delta is based on that change's text, so archive `reduce-spread-overshoot-steps` first.
