# Design

## Context

`handlePreheatingSequence()` in `src/machine_task.cpp` runs one loop iteration per carousel index:
1. Dwell for `PREHEAT_DWELL_MS` (5000) active milliseconds. Pause time is excluded through `activeElapsedSince()`.
2. Sample the pan at Station 1 and drive forced-air cooling above 145°C.
3. Advance one notch with `handleStationMoving(1)`.

All four stations share the same dwell, because the carousel holds still as a whole. Pan state (`panTemps[]`, `panTempKnown[]`) is local to the function and resets on every preheat start or restart. Pure, host-testable helpers live in `include/preheat_control.h` and are covered by `test/test_preheat_control`.

## Goals / Non-Goals

**Goals:**
- Select the per-index dwell (8 / 5 / 3 s) with one pure function that can be unit-tested without hardware.
- Keep the existing loop structure, cooling, routing, OLED publishing, and pause/stop handling exactly as they are.

**Non-Goals:**
- Making the dwell durations or the 100°C threshold operator-configurable.
- Changing the 130°C completion target, the 145°C cooling threshold, or the production cooking dwell.

## Decisions

1. **Pure selector in `preheat_control`.** Add `stationDwellMs(indexCount, panTemps, panTempKnown)` with these constants:
   - `FIRST_CYCLE_DWELL_MS = 8000`
   - `STANDARD_DWELL_MS = 5000`
   - `HOT_DWELL_MS = 3000`
   - `FAST_DWELL_THRESHOLD_C = 100.0f`

   It returns the values below. The helper header has no Arduino dependency, so the existing native Unity tests can cover it.

   | Condition | Dwell |
   |---|---|
   | `indexCount < PAN_COUNT` | 8000 ms |
   | All four pans known and `> 100.0f` | 3000 ms |
   | Otherwise | 5000 ms |

   *Alternative:* inline `if`s in `machine_task.cpp`. Rejected because that code cannot be tested on the host.
2. **Count indexes, not pans.** `preheatIndex` starts at 0 when P0 is validated and increments after each successful `handleStationMoving(1)`. The "first cycle" is `preheatIndex < 4`. This matches "machine rotates once and each pan reaches Station 1" and survives cold-pan rerouting, which does not change index count. It lives in the preheat session (Decision 6). It resets only for a new order, so resuming after an override does not repeat the 8-second first cycle.
3. **Select the dwell once, at dwell start.** Compute `const uint32_t dwellMs = stationDwellMs(...)` before `startDwell` and use it in place of `PREHEAT_DWELL_MS` for the loop bound and remaining-time math. A reading that crosses 100°C mid-dwell affects the next index only. This keeps the remaining-time arithmetic from underflowing and gives a predictable hold per index. *Alternative:* re-evaluate every 100 ms slice. Rejected because shortening a dwell already past 3 s would end it abruptly and complicate the math for no benefit.
4. **Strict `> 100°C`, with fallback.** Per the user's decision, all four pans must exceed 100°C to get 3 s. If any latest reading is ≤100°C or unknown, the dwell returns to 5 s. No latch is kept, so the selector is stateless beyond `indexCount`.
5. **Log the actual dwell.** Replace hard-coded "5s" strings with `%lu`-formatted `dwellMs / 1000`, and log the dwell stage (first-cycle / standard / hot) once per index. This keeps serial traces truthful for field diagnosis.
6. **Persistent preheat session.** Move the function-local preheat state into a file-static `PreheatSession` struct in `machine_task.cpp`. It holds:
   - `referenced`: whether P0 has been validated
   - `panTemps[]` and `panTempKnown[]`
   - `panRouteStations[]`
   - `currentPan`: the pan at Station 1 at the last stopped notch
   - `preheatIndex`
   - `coldPanRoutingActive`
   - `routesAdvanced`: set after routes step and before the advance move, cleared once the move completes
   - `maintenanceNotches`

   `handlePreheatingSequence(bool resume)` does one of the following:
   - **Fresh start** (`resume == false`, or `!referenced`): the session is reset and today's flow runs.
   - **Resume**: it validates a fresh notch with the existing `findFreshStationNotch()`, applies the shift, increments `preheatIndex` by 1, republishes readings to the OLED, and enters the same dwell loop.

   *Alternative:* save and restore only on override. Rejected because a single struct is simpler and removes the copy step.
7. **Shift = maintenance notches + 1, for both interruption points.** The rule is the same whether preheat paused during a dwell (carousel at the notch of pan `k`) or mid-advance (carousel between `k` and `k+1`):
   - The next notch reached by maintenance or by the resume seek is always `k+1`.
   - Each further notch at which maintenance stops adds one.
   - So the pan at Station 1 after the resume seek is `(k + N + 1) mod 4`.

   Routes are stepped `N + 1` times, minus one if `routesAdvanced`, because the loop already stepped them before an interrupted advance. Repeated overrides accumulate into `N` until a resume seek succeeds. Pure helpers `panAfterNotches(pan, n)` and `advanceRoute(station, n)` go in `preheat_control.h` for testing.
8. **Counting point.** In `runMaintenanceLoop()`, when `preserveProduction && productionIsPreheating && preheatSession.referenced`, increment `maintenanceNotches` each time `handleStationMoving(1, false)` returns true. It returns true only after stopping at a detected notch, so a move interrupted mid-way is not counted. That is correct, because the resume seek's `+1` covers the next notch.
9. **Order loop.** A new order calls `handlePreheatingSequence(false)`. After an override (`productionRestartRequested`), it calls `handlePreheatingSequence(true)`. Stop, emergency stop, and fault still return to IDLE, and the next START begins a fresh session.

## Risks / Trade-offs

- [A 3 s dwell gives forced-air cooling less time to pull a >145°C pan down.] → This is intended: the user wants gradual temperature change. Cooling still runs within each dwell, and the pan cools further while traveling.
- [8 s on the first cycle lengthens cold-start preheat by about 12 s total (4 × 3 s).] → This is accepted. It is offset by the 3 s hot-stage dwell later.
- [In the hot stage, a burner station holds a cold-routed pan for only 3 s.] → This can only happen if every latest reading is above 100°C while a pan is below 130°C. The route still continues each revolution until the pan reads ≥130°C, so completion is never skipped.

- [If the carousel is turned by hand while paused, the notch count no longer matches the pans.] → This was accepted by the user. It is logged on resume with the old pan, the counted notches, and the new pan, so field staff can spot a mismatch.
- [The resume seek moves the carousel one notch even after cleaning, which does not move the carousel.] → This gives one consistent rule, because a fresh-notch validation always leaves the current notch. That pan gets one fewer dwell, which is harmless because completion still requires all four pans ≥130°C.
- [An override during the "Exiting PRE-HEATING" message (after the ready alert) still returns to IDLE.] → This is existing behavior, outside the preheat loop, and not changed here.

## Migration Plan

This is a firmware-only change with no persisted-setting or EEPROM layout changes. To roll back, reflash the previous firmware.
