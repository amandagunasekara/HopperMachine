# Tasks

## 1. Dwell Selection Helper

- [x] 1.1 Add `FIRST_CYCLE_DWELL_MS` (8000), `STANDARD_DWELL_MS` (5000), `HOT_DWELL_MS` (3000), `FAST_DWELL_THRESHOLD_C` (100.0f), and a pure `stationDwellMs(indexCount, panTemps, panTempKnown)` to `include/preheat_control.h`. Verify it compiles in both the native test env and the ESP32-S3 build.
- [ ] 1.2 Add Unity tests to `test/test_preheat_control/test_main.cpp` covering these cases, and verify they pass with `pio test -e native -f test_preheat_control`:
  - indexes 0–3 return 8000 regardless of temperatures
  - index ≥4 with any unknown pan returns 5000
  - index ≥4 with any pan at exactly 100.0°C returns 5000
  - index ≥4 with all pans >100°C returns 3000
  - a later reading of ≤100°C falls back to 5000

## 2. Preheat Sequence Integration

- [x] 2.1 In `handlePreheatingSequence()`:
  - Add an index counter that resets for each new order and increments after each successful `handleStationMoving(1)`.
  - Compute `dwellMs` from `stationDwellMs()` once at each dwell start.
  - Replace `PREHEAT_DWELL_MS` in the dwell loop bound and remaining-time math, then remove the unused constant.

  Verify the firmware builds and that cooling, routing, OLED publishing, and pause/stop paths are unchanged in the diff.
- [x] 2.2 Replace hard-coded "5s"/"5 active seconds" preheat log strings with the actual dwell in use, and log the dwell stage (first-cycle / standard / hot) per index. Verify by grepping `src/machine_task.cpp` for leftover fixed "5s" preheat messages.

## 3. Resume Preheat In Place After Overrides

- [ ] 3.1 Add pure `panAfterNotches(pan, notches)` and `advanceRoute(station, steps)` to `include/preheat_control.h`, with Unity tests for wraparound, zero steps, `NO_STATION` staying unrouted, and a large notch count. Verify the test file compiles and the tests pass.
- [x] 3.2 Move preheat state into a file-static `PreheatSession` in `src/machine_task.cpp`, and give `handlePreheatingSequence(bool resume)` a resume path:
  - validate a fresh notch
  - shift the pan by maintenance notches + 1 and the routes by the same count minus one if `routesAdvanced`
  - increment `preheatIndex`
  - republish readings
  - log old pan, counted notches, and new pan

  A fresh start, or a resume with no validated P0, resets the session. Verify the firmware builds.
- [x] 3.3 Count notches in `runMaintenanceLoop()` only while maintenance runs over preheating that has a validated P0. In the order loop, call `handlePreheatingSequence(false)` for a new order and `handlePreheatingSequence(true)` after an override. Verify the firmware builds and the old "Restarting the complete preheating phase" path is gone.

## 4. Verification

- [ ] 4.1 Run the focused preheat tests, the full native test suite, the ESP32-S3 firmware build, and `openspec validate preheat-adaptive-station-dwell --strict`. Resolve any failures.
- [ ] 4.2 Under supervised, safe conditions with no batter, verify on hardware via serial log and OLED:
  - the first four indexes hold ~8 s
  - later indexes hold ~5 s
  - indexes drop to ~3 s once all four pans read >100°C, and return to 5 s if any pan reads ≤100°C
  - forced-air cooling still triggers above 145°C within 3 s and 5 s dwells
  - after maintenance rotates the carousel N notches during preheat, UP resumes with the correct pan identity at Station 1 (log shows old pan, N, new pan), readings stay on the OLED, and the 8 s cycle is not repeated
  - after cleaning during preheat, UP resumes in place one notch on
  - a new order always starts a fresh preheat
