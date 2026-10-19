# Tasks

## 1. Dwell Stage Selection

- [x] 1.1 In `include/preheat_control.h`:
  - add `BURNER_PRIORITY_DWELL_MS` (5000) and `PASS_THROUGH_DWELL_MS` (1500)
  - add `enum class DwellStage`, `selectDwellStage(indexCount, panTemps, panTempKnown, stationOnePan)`, `dwellMsFor(stage)`, and `dwellStageName(stage)`, with the precedence in design.md Decision 3
  - find burner pans from `stationOnePan` (Station 2 = pan − 1, Station 3 = pan − 2, mod 4)
  - make `stationDwellMs()` take `stationOnePan` and delegate to the new functions

  Verify the ESP32-S3 build compiles.
- [ ] 1.2 Update and extend `test/test_preheat_control/test_main.cpp`. Rework the existing `stationDwellMs` tests for the new `stationOnePan` parameter so each still isolates its intended stage. Add cases for:
  - the first cycle overriding a cold pan at a burner
  - a cold pan at Station 2 and, separately, at Station 3 → 5000 even when all pans are >100°C
  - burner priority beating pass-through
  - pass-through when Station 1 is at exactly 130.0°C → 1500
  - Station 1 at 129.9°C with no cold burner pan → 3000 or 5000 per the 100°C rule
  - an unknown pan at a burner not triggering burner priority
  - Station 2/3 pan index wraparound for `stationOnePan` 0 and 1
  - a replay of order #78 indexes 16–18 → 5000, 5000, 1500

  Verify the test file compiles with `-Wall -Wextra`, and that the tests pass where a host compiler is allowed.

## 2. Preheat Sequence Integration

- [x] 2.1 In `handlePreheatingSequence()`:
  - compute the `DwellStage` once at dwell start from `preheatIndex`, the session readings, and `currentPan`
  - use `dwellMsFor(stage)` for the dwell loop
  - replace the millisecond-comparison stage label with `dwellStageName(stage)` in the index and route log lines, formatting 1.5 s correctly rather than truncating it to "1s"

  Verify the firmware builds and the diff leaves cooling, routing, OLED publishing, resume, and pause/stop paths unchanged.

## 3. Verification

- [ ] 3.1 Run the focused preheat tests and the full native suite on CI or an allowed machine, build the ESP32-S3 firmware, and run `openspec validate preheat-cold-pan-priority-dwell --strict`. Resolve any failures.
- [ ] 3.2 Flash with `pio.exe ... -t upload --upload-port COM7` under supervised, safe conditions with no batter, and capture a full preheat with `-f log2file`. Verify:
  - indexes 0–3 still hold 8 s
  - every index with a below-130°C pan at Station 2 or 3 holds 5 s (`burner-priority`)
  - indexes where only at-target pans pass Station 1 hold 1.5 s (`pass-through`)
  - forced-air cooling still triggers above 145°C
  - total preheat time compared with order #78's ~3.25 min from a similar cold start
