# Design

## Context

See proposal.md for motivation. Current flow per order cycle in the `machineTask` order loop:
1. `handleStationMoving` advances the carousel one notch.
2. `handleStationStopped` shifts `stationQueue[0..2]`. If the hopper leaving S3 for S4 is tracked (`1`), it increments `deliveredHoppers`, copies it to `completedHoppers`, and beeps when the count reaches the target.
3. The lid closes.
4. `handleTempCheck` runs, which may set `skipPouring`.
5. If not skipped: level check, relays, then `handleSpreadMoving`, which sets `stationQueue[0] = 1` on an accepted pour.
6. The cook dwell runs and the lid opens.
7. STEP 8 ends the order when `deliveredHoppers >= targetHoppers`.

Who reads the counters:
- telemetry (`sendTelemetryToPi`, the periodic sender) and the OLED progress line read `deliveredHoppers`
- the OLED banner checks `deliveredHoppers >= targetHoppers`

`restartHopperMakingIfRequested()` clears the queue after an override. Order placement in `main.cpp` and `display_task.cpp` resets all three counters and the queue.

## Goals / Non-Goals

**Goals:**
- Count at the accepted pour, pour exactly the target, and end the order only after the last poured hopper reaches removal.
- Keep the counting rules in one pure, testable place.

**Non-Goals:**
- Recovering carousel positions after maintenance. The queue is still cleared; only the count is corrected.
- Changing pour validation, the cook dwell, preheat, or the telemetry message format.

## Decisions

1. **Field meanings:**
   - `completedHoppers` becomes the **pour count**. It's what the OLED and the Pi see, and what drives "stop pouring".
   - `deliveredHoppers` stays the **Station 4 removal count**. It's logged only and no longer ends the order.

   There's no new field and no struct-layout change; order resets already zero both. *Alternative:* a new `pouredHoppers` field. Rejected because it would leave `completedHoppers` as a confusing duplicate.
2. **Pure helpers in `include/order_progress.h`:**

   | Helper | Returns |
   |---|---|
   | `inFlightCount(queue)` | number of `1` entries in `stationQueue` |
   | `shouldPour(completed, target)` | `target > 0 && completed < target` |
   | `isOrderComplete(completed, target, queue)` | `target > 0 && completed >= target && inFlightCount(queue) == 0` |
   | `countAfterQueueClear(completed, queue)` | `max(0, completed − inFlightCount(queue))` |
   | `countAfterAcceptedPour(completed, target)` | `min(target, completed + 1)` |

3. **Count point.** In `handleSpreadMoving()`, both accepted branches (verified and unverified) set `completedHoppers = countAfterAcceptedPour(...)` while holding `g_sharedMutex`, then log `[POUR COUNT] n / target`. The existing `sendTelemetryToPi()` right after the pour then carries the new count. The rejected branch doesn't count.
4. **Finishing cycles.**
   - Before STEP 4, the loop reads `shouldPour()` under the mutex. When it's false, the cycle skips `handleTempCheck`, the level check, the relays, and the spread, and logs `[ORDER FINISHING] count reached; cooking N remaining hopper(s)`.
   - The station move, lid, and full cook dwell still run, so in-flight hoppers get their burner time.
   - STEP 8 uses `isOrderComplete()` in place of the `deliveredHoppers` comparison.
   - The same check, `finishOrderIfComplete()`, also runs right after `handleStationStopped()`. So the order ends, with the beep, `Completed` and stop, the moment the last counted hopper reaches Station 4, with no extra empty cook dwell. This was added after hardware order #118, where the beep came only after one more 20 s hold, plus another after a maintenance restart.
5. **Station 4.** `handleStationStopped()` keeps the queue shift and increments `deliveredHoppers` with its removal log. It no longer touches `completedHoppers` or beeps. The beep happens only in STEP 8, through the existing `triggerOrderCompleteBeep()`.
6. **Override restart.** `restartHopperMakingIfRequested()` computes `countAfterQueueClear()` before zeroing the queue. If the count changes, it logs `[Restart] N in-flight hopper(s) un-counted; progress X -> Y / T`.
7. **Display and telemetry.**
   - The progress line, the telemetry `completed` value, and the percentage use `completedHoppers`.
   - The banner uses `isOrderComplete()` on the snapshot's counters and queue. That's true from the final queue shift until STEP 8 clears the order, which roughly matches the timing of today's banner.

## Risks / Trade-offs

- [Finishing adds up to three cook dwells (~3 × 20 s at the current CookTime) with no pours.] → Today those dwells already happen, but with three wasted extra pours. Total order time is about the same.
- [A pause during the finishing cycles.] → It behaves as any pause. On an override restart, the remaining in-flight hoppers are un-counted, so the machine pours replacements and finishes again.
- [The Pi dashboard sees `completed` reach the target up to three cycles before `Completed` status.] → This matches "counted when poured". The status string stays `PROCESSING` until the finish.
- [Hoppers poured before this firmware is flashed during an active order.] → Flash only between orders. Placing an order resets all counters.

## Migration Plan

This is firmware-only, with no EEPROM or struct-layout change. Flash between orders. To roll back, reflash the previous firmware.
