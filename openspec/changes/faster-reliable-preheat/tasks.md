# Tasks

## 1. Shared limits and preheat helpers

- [x] 1.1 Add `include/pan_temp_limits.h` with `MIN_PAN_TEMP_C` and `MAX_PAN_TEMP_C` (design D1). Remove the copies in `src/machine_task.cpp` and include the header there and in `include/preheat_control.h`. Set `TARGET_TEMP_C = MIN_PAN_TEMP_C`, and add `REMINDER_TEMP_C = 130.0f` for the third-burner reminder. Verify with `grep -n "MIN_PAN_TEMP_C\s*=\|MAX_PAN_TEMP_C\s*=\|TARGET_TEMP_C\s*=" src include` that each value is defined once, and that the firmware builds.
- [x] 1.2 In `preheat_control.h`, add:
  - `HoldMode` / `HOLD_MODE`
  - `MEASURE_DWELL_MS`, `MAX_ADAPTIVE_HOLD_MS`, `TARGET_MARGIN_C`, `DEFAULT_RATE_CPS`, `MAX_RATE_CPS`, `DEFAULT_MOVE_MS`, `SETTLE_MS`, `MAX_MEASURE_HOLD_MS`
  - `stopsUntilStationOne()`, `learnedRate()`, `adaptiveHoldMs()` and `holdComplete()`

  Follow design D2–D5. Keep the FIXED-mode functions unchanged. Verify the firmware builds.
- [x] 1.3 Update `test/test_preheat_control/test_main.cpp`:
  - change the completion and cold-pan tests to use `TARGET_TEMP_C` (shared minimum) edges
  - add tests for `stopsUntilStationOne` for every station
  - `learnedRate`: the spec example 100 → 118 °C in 30 s gives 0.6, a non-positive slope gives the default, dt < 1 s gives the default, clamping
  - `adaptiveHoldMs`: survey (unknown pan) → 1000; a cold pan at Station 1 → 1000; a pan that needs a whole extra lap → 1000; the spec example needing about 2 s extra → about 3000; extra capped at 8000; all pans hot → 1000
  - `holdComplete` at the 1 s, 3 s and 8 s edges, with and without a settled reading
  - the reminder still at 130 °C

  Verify with `g++ -std=c++17 -Wall -Wextra -fsyntax-only`. Running the suite needs CI or a machine where native tests can build.

## 2. Preheat loop

- [x] 2.1 Extend `PreheatSession` with the session clock, per-pan visit reading, time and rate, and `lastMoveMs` (design D3). Reset them in `startPreheatingSession()` and keep them on resume. Time each preheat advance and store its active duration. Verify it builds.
- [x] 2.2 Select each hold by `HOLD_MODE`: ADAPTIVE uses `adaptiveHoldMs(...)`, FIXED uses the existing bands. Log the hold, its reason and the deciding pan, for example `Index N: 2.6s adaptive hold (P3 predicted 134.1C at next reading)` or `Index N: 1.0s survey hold`. Verify it builds.
- [x] 2.3 Apply the settled-reading rule and `holdComplete()` in the hold loop (design D5). Only samples taken at least 500 ms after the stop update readings, routing and cooling. At the end of a hold with a settled reading, update the pan's learned rate and visit reading. Keep pause handling, cooling within the hold, and the "No valid sensor sample" path. Verify by code review against the spec scenarios "Station 1 reading waits for the carousel to settle", "Measure hold extends for a missing reading" and "Heating rate is learned per pan", and that it builds.
- [x] 2.4 Log `[PRE-HEAT Summary]` before the ready alert (design D6). Update the start and completion log text to show the configured completion temperature instead of a hardcoded 130 °C. Verify it builds and that `grep -n "130C" src/machine_task.cpp` only shows the third-burner reminder line.

- [x] 2.5 Set the preheat finish temperature to `MIN_PAN_TEMP_C − 5` (`TARGET_OFFSET_C`), rebase the preheat tests on `TARGET_TEMP_C`, and show `PREHEAT TIME: m:ss` (active, pauses excluded) under `CHECKING PAN` plus `MIN TARGET` from the constant on the preheating screen (design D7). Add an `activeElapsedMs` test to `test_cycle_countdown`. Verify the firmware builds and the tests compile.

## 3. Build

- [x] 3.1 Build the ESP32-S3 firmware and run `openspec validate faster-reliable-preheat --strict`. Verify both pass.

## 4. Hardware verification (with batter, compressor on, production burner settings)

- [ ] 4.1 ADAPTIVE cold-start order with a timestamped log. Confirm:
  - the first lap uses about 1 s survey holds
  - holds after it are 1 s except where the log shows an adaptive extension
  - no hold exceeds 8 s
  - preheat ends only after all four settled readings are at least `MIN_PAN_TEMP_C` − 5 °C
  - the OLED preheat time counts up during preheat and matches the summary's active time within about 1 s
  - the first production cycles do not skip pans for being too cold
  - the summary line shows the active time and learned rates
- [ ] 4.2 A/B test: run a FIXED-mode cold-start order with similar starting pan temperatures and burner settings. Compare the two `[PRE-HEAT Summary]` times with each other and with the 2026-10-27 baseline (about 170 s heating loop). Keep ADAPTIVE only if it is faster; otherwise set `HOLD_MODE = FIXED` and update the spec. Record both times here.
- [ ] 4.3 Pause for about 10 s during a survey hold and during an adaptive hold, then resume. Confirm the hold continues, the settle rule still applies, learned rates are not distorted by the pause, and the summary time excludes it. Confirm a maintenance override during preheat still resumes in place with readings and rates kept.
