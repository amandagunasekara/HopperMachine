# Tasks

## 1. Counting Rules

- [ ] 1.1 Create `include/order_progress.h` with `inFlightCount`, `shouldPour`, `isOrderComplete`, `countAfterQueueClear`, and `countAfterAcceptedPour` (design.md Decision 2). Add `test/test_order_progress/test_main.cpp` covering:
  - counting up to and capped at the target
  - `shouldPour` false at the target and for target 0
  - completion only when the queue is empty: 50/50 with `[0,1,1]` is not complete, 50/50 with `[0,0,0]` is
  - un-counting 1–3 in-flight hoppers, and never below 0

  Verify the test file compiles with `-Wall -Wextra` and passes where a host compiler is allowed.

## 2. Machine Task

- [x] 2.1 In `handleSpreadMoving()`, increment `completedHoppers` with `countAfterAcceptedPour` in both accepted-pour branches under the mutex, and log `[POUR COUNT]`. The rejected branch stays uncounted. Verify by reading the diff that the rejected path is unchanged.
- [x] 2.2 In `handleStationStopped()`, keep the queue shift and the `deliveredHoppers` removal log. Remove the `completedHoppers` copy and the beep. Verify `triggerOrderCompleteBeep()` is now called only from the order-finish path.
- [x] 2.3 In the order loop:
  - before STEP 4, skip the temperature check and STEP 5 when `!shouldPour(...)`, logging `[ORDER FINISHING]`, while keeping the station move, lid, and cook dwell
  - replace the STEP 8 condition with `isOrderComplete(...)`

  Verify the firmware builds and the finish path still sends `Completed`, beeps once, stops, and clears the order.
- [x] 2.4 In `restartHopperMakingIfRequested()`, apply `countAfterQueueClear` before zeroing the queue, and log the adjustment. Update the existing "delivered progress and order remain unchanged" log text. Verify the firmware builds.
- [x] 2.5 Switch `sendTelemetryToPi()` and the periodic telemetry sender from `deliveredHoppers` to `completedHoppers` for `completed`, the percentage, and change detection. Verify by grep that no telemetry path still reads `deliveredHoppers`.

## 3. OLED

- [x] 3.1 In `display_task.cpp`, show `completedHoppers` on both progress lines, and use `isOrderComplete` on the snapshot for the ORDER COMPLETE banner. Verify the firmware builds without new warnings.

## 3b. Finish feedback (added 2026-10-29)

- [x] 3.2 Add `order_progress::progressPercent()`: 99% while the count equals the target but hoppers remain on Stations 1–3, and 100% only when the order is complete. Use it for the OLED progress lines and `sendTelemetryToPi()`, and add tests to `test_order_progress`. Verify the firmware builds and the tests compile.
- [x] 3.3 Make the order-complete alert three 400 ms beeps with 200 ms gaps, stopping early on a control request with the buzzer off. Verify it builds and that `triggerOrderCompleteBeep()` is still called only from the order-finish path.

## 4. Verification

- [ ] 4.1 Run the full native test suite on CI or an allowed machine, build the ESP32-S3 firmware, and run `openspec validate count-hoppers-at-pour --strict`. Resolve any failures.
- [ ] 4.2 On hardware, under supervision with no batter, run a 3-hopper local order with preheat bypass ON and verify:
  - the count goes 1, 2, 3 at each accepted pour, as shown in the logs and on the OLED
  - after the third pour, the next cycles log `[ORDER FINISHING]` with no relay or spread activity
  - after the third pour the OLED shows 99% (3/3) until the third hopper reaches Station 4
  - the order ends with three long beeps, 100% and `Completed` only after the third hopper reaches Station 4
  - a maintenance override with hoppers in flight logs the un-count, and the machine pours replacements
