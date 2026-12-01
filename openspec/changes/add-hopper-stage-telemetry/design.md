# Design

## Context

See proposal.md for motivation. The current firmware, with the uncommitted `count-hoppers-at-pour` work applied, behaves like this:

- **Station layout:**
  - S1 is the pour station.
  - S2 is Burner 1.
  - S3 is Burner 2.
  - S4 is removal.

  `g_shared.stationQueue[0..2]` mirrors S1–S3 and holds only `0` or `1`.
- **Each cycle runs these steps in order:**
  1. `handleStationMoving`
  2. `handleStationStopped` shifts the queue and logs S4 arrivals, then calls `sendTelemetryToPi()`.
  3. Lid.
  4. Temperature check, or skip.
  5. Level check, then `handleRelaySequence`, then `handleSpreadMoving`. The spread evaluates the pour, sets `completedHoppers` and `stationQueue[0]`, and then calls `sendTelemetryToPi()`.
  6. Cook dwell.
- **`sendTelemetryToPi()`** only sends when the percentage, `completedHoppers`, or the state has changed, or when 3 s have passed since the last send. It runs only from those two call sites. It uses a 256-byte stack buffer.
- **Three other places build their own telemetry frames with `snprintf`:**
  - `finishOrderIfComplete()` builds the `Completed` frame.
  - `main.cpp` builds the frame for a `PLACE_ORDER` from the Pi.
  - `display_task.cpp` builds the frame for a local order start.
- **UART:** it runs at 115200 baud. The driver is installed with a **0-byte TX buffer**, so `uart_write_bytes` blocks the calling task until the bytes reach the hardware FIFO, at about 11.5 bytes/ms. ESP-IDF serializes concurrent `uart_write_bytes` calls with its TX mutex, so frames from different tasks don't interleave.
- **Order size:** nothing caps the target.

## Goals / Non-Goals

**Goals:**
- Derive each hopper's stage from a small, exact piece of state rather than from inferred timing.
- Use one JSON writer for all five frame builders, so frames can't drift apart.
- Avoid adding noticeable blocking time to the machine task.

**Non-Goals:**
- Detecting when the operator physically removes a hopper.
- Recovering hopper positions after an override restart. The existing un-count rule applies.
- Changes to the Pi software.
- Adding the `delivered` field. It isn't in this firmware's frames today.

## Decisions

1. **The queue stores hopper numbers.** `stationQueue[i]` holds the number of the hopper at station i+1, with `0` meaning empty.
   - On an accepted pour, `handleSpreadMoving()` stores the new `completedHoppers` value, which is the hopper's number, in `stationQueue[0]` instead of `1`.
   - `order_progress::inFlightCount` and the S4 arrival check in `handleStationStopped()` change from `== 1` to `> 0`.

   With these changes, the existing queue shift, clears, and completion logic all work unchanged.
   *Alternative:* a parallel `stationHopperId[3]` array. Rejected, because it would need to be shifted and cleared in step with the queue in five places.
2. **A `pourInProgress` flag marks a hopper as `pouring` before it's counted.** `bool pourInProgress` is added to `SharedData`.
   - It's set under the mutex in the order loop, right before `handleRelaySequence()`, followed by a `sendTelemetryToPi()` call.
   - It's cleared in `handleSpreadMoving()` in the same critical section that evaluates the pour.
   - It's also cleared at the top of each cycle, so an aborted pour doesn't stay `pouring`, and everywhere the order or queue is reset: order placement, `restartHopperMakingIfRequested()`, and `finishOrderIfComplete()`.

   While the flag is set, hopper `completedHoppers + 1` is `pouring`.
3. **The stage rule is a pure function** in the new `include/hopper_status.h`:

   ```
   stageOf(id, completed, queue, pourInProgress):
     pourInProgress && id == completed + 1  -> POURING
     queue[0] == id                         -> POURING
     queue[1] == id || queue[2] == id       -> COOKING
     id <= completed                        -> COMPLETED   // counted and no longer on S1–S3
     otherwise                              -> PENDING
   ```

   Every counted hopper that isn't in the queue has reached S4. The override un-count lowers `completed` when it clears the queue, so un-counted numbers fall back to `PENDING` with no extra state. A rejected pour clears `pourInProgress` without counting, so its hopper reverts to `PENDING`.
4. **One frame writer.** `hopper_status::writeTelemetryFrame(buf, cap, orderId, status, completed, target, pct, temp, queue, pourInProgress)` writes the whole newline-terminated frame. Existing fields keep their current order, and `,"hoppers":[...]` goes last. It returns the length, or 0 if the frame would not fit.
   - When `target > MAX_LISTED_HOPPERS` (100), it leaves out `hoppers`, and callers log `[TX -> Pi] hopper list omitted (target N > 100)` once per order.
   - Callers pass `static char frame[TELEMETRY_FRAME_MAX]`, about 3.5 KB. Each calling file has its own buffer, which keeps 3.5 KB off small task stacks.
   - All five builders call this writer: `sendTelemetryToPi`, `finishOrderIfComplete`, `main.cpp`, and `display_task.cpp`. The `Completed` frame passes `completed = target` with an empty queue, so every hopper reads `completed`.
5. **Stage changes trigger a send.** `sendTelemetryToPi()` also remembers the last `stationQueue[0..2]` and `pourInProgress`, and sends whenever they change. Stages depend only on these and on `completedHoppers`, which is already tracked. Calls are added:
   - after setting `pourInProgress`, from Decision 2
   - after the override restart clears the queue
6. **A UART TX ring buffer.** `uart_driver_install` gets a 4096-byte TX buffer instead of 0, so `uart_write_bytes` copies the frame and returns. Without it, a 100-hopper frame of about 3.3 KB would block the machine task for about 290 ms, up to three times per cycle. Baud rate and the wire format stay unchanged.
   *Alternative:* a compact array of stage strings, without `id`. Rejected, because the user chose the explicit `{"id","stage"}` objects.

## Risks / Trade-offs

- [The Pi's line reader or JSON parser may have a smaller buffer than the new frames. A 5-hopper frame is about 330 bytes; a 100-hopper frame is about 3.3 KB.] → Confirm the Pi's read limit before flashing. Raise `MAX_LISTED_HOPPERS` or lower it to match.
- [More telemetry traffic. Up to about three extra frames per cycle.] → Frames are still sent only on state change or at the existing 3 s heartbeat at the two call sites, plus pour start and restart. With the TX buffer, the machine task doesn't wait on them.
- [A hopper stays `completed` after the operator removes it.] → This is intended. The firmware has no removal sensor.
- [A pour interrupted by a pause stays `pouring` while paused.] → This is correct, because batter feeding resumes or the cycle restarts. A restart clears it.
- [Changing `== 1` to `> 0` touches the in-flight `count-hoppers-at-pour` helpers.] → Its tests use `1` as the occupied value, and `1` is still occupied under `> 0`, so they keep passing. New tests cover numbers greater than 1.

## Migration Plan

This is firmware-only, with no EEPROM change. `SharedData` gains one `bool`, which is RAM only. Flash between orders. Update the Pi software to read `hoppers` before or after flashing; older Pi code ignores the field if its parser ignores unknown keys. To roll back, reflash the previous firmware.

## Open Questions

- What is the largest line the Pi's UART reader accepts? This only adjusts `MAX_LISTED_HOPPERS`; it doesn't change the approach.
