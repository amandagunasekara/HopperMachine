# Proposal

## Why

Telemetry sent to the Raspberry Pi carries only order totals:

```json
{"type":"telemetry","order_id":77,"status":"PROCESSING","completed":2,"target":5,"percentage":40,"temp":160.0}
```

From this, the Pi can't tell which hopper is being poured, which is on a burner, which is done, and which hasn't started. The Pi needs that per-hopper stage to show live progress for an ongoing order.

## What Changes

- Every telemetry frame sent to the Pi gains a `hoppers` array with one entry per hopper in the order, numbered `1..target`. Each entry is `{"id":N,"stage":"<stage>"}`.
- Each hopper is in one of four stages:

  | Stage | Meaning |
  |---|---|
  | `pending` | Not yet poured. Batter pouring for it hasn't started. |
  | `pouring` | Its batter pour at Station 1 is in progress, or it was poured and is still at Station 1. |
  | `cooking` | It's at Station 2 (Burner 1) or Station 3 (Burner 2). |
  | `completed` | It has reached Station 4, the removal station. |
- Hopper numbers follow pour order. Hopper N is the N-th accepted pour of the order.
- The firmware starts tracking which hopper is on which station. Today it only tracks whether each station is occupied.
- Telemetry is also sent when a hopper changes stage and the totals don't. One example is a hopper moving from `pouring` to `cooking`.
- Example frame for a 5-hopper order, with hopper 1 on a burner and hopper 2 being poured:

  ```json
  {"type":"telemetry","order_id":77,"status":"PROCESSING","completed":1,"target":5,"percentage":20,"temp":160.0,
   "hoppers":[{"id":1,"stage":"cooking"},{"id":2,"stage":"pouring"},{"id":3,"stage":"pending"},{"id":4,"stage":"pending"},{"id":5,"stage":"pending"}]}
  ```
- **Compatibility:** existing fields keep their names, meanings, and order, and `hoppers` is appended at the end of the frame. A Pi parser that ignores unknown keys keeps working. Frames get longer: a 5-hopper order adds about 150 bytes. The Pi's line reader must accept the longer frames.
- Unchanged:
  - when a hopper counts toward the order
  - how the order finishes
  - pour validation
  - OLED content
  - UART baud rate and wire format. The UART driver gets a TX buffer so the longer frames don't stall the machine task.

## Capabilities

### New Capabilities

- `hopper-status-telemetry`: the per-hopper stage list in Pi telemetry. Covers stage definitions, hopper numbering, when frames are sent, and size limits.

### Modified Capabilities

None. The `order-progress-counting` rules from the in-flight `count-hoppers-at-pour` change are used as they are.

## Impact

- `include/shared.h`:
  - `stationQueue[3]` will hold the hopper number at each of Stations 1–3, with `0` for empty.
  - New flag `pourInProgress`.
- `include/order_progress.h`: "occupied" checks change from `== 1` to `> 0`.
- New host-testable header `include/hopper_status.h` holds the stage rules and the JSON writer. Tests go in `test/test_hopper_status/`.
- `src/machine_task.cpp`:
  - The pour stores the hopper number, and the pour start and end set and clear `pourInProgress`.
  - The Station 4 check changes to `> 0`.
  - `sendTelemetryToPi()` and the `Completed` frame use the shared JSON writer.
- `src/main.cpp` and `src/display_task.cpp`: the order-start frames include the `hoppers` array, with every hopper pending, and also reset `pourInProgress`.
- Raspberry Pi software: has to read `hoppers` to show per-hopper progress. That work is outside this firmware repo.
- **Sequencing:** this change builds on the uncommitted, unarchived `count-hoppers-at-pour` change, which counts hoppers at pour time. Archive or commit that change first.
