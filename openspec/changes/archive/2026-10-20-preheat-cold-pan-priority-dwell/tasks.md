# Tasks

## 1. Hold Selection

- [x] 1.1 In `include/preheat_control.h`:
  - add `COLD_BAND_C` (80), `WARM_BAND_C` (115) and `PREHEAT_COOL_TEMP_C` (140)
  - replace `DwellStage` with `COLD` / `WARM` / `HOT`
  - make `selectDwellStage(panTemps, panTempKnown)` use the coldest pan, treating unknown pans as cold
  - map `dwellMsFor` to 8000 / 5000 / 3000, and `dwellStageName` to `cold` / `warm` / `hot`
  - remove the first-cycle, burner-priority and pass-through logic and their constants

  Verify the ESP32-S3 build compiles.
- [ ] 1.2 Rewrite the hold tests in `test/test_preheat_control/test_main.cpp`, covering:
  - unknown pans → 8 s
  - one pan at 79.9 with the others hot → 8 s
  - all pans ≥ 80.0, with one at 114.9 → 5 s
  - all pans ≥ 115.0 → 3 s
  - a pan cooling from the 3 s band back to 5 s and to 8 s
  - stage names

  Verify the test file compiles with `-Wall -Wextra` and passes where a host compiler is allowed.

## 2. Preheat Sequence Integration

- [x] 2.1 In `handlePreheatingSequence()`:
  - select the stage from the readings only
  - log the coldest reading with the stage
  - switch preheat cooling to `PREHEAT_COOL_TEMP_C` (140)
  - update the dwell summary log

  Leave `MAX_PAN_TEMP_C` (145) in production's `handleTempCheck`. Verify the firmware builds, and confirm by grep that production cooling still uses 145.

## 3. Verification

- [ ] 3.1 Run the focused preheat tests and the full native suite on CI or an allowed machine, build the ESP32-S3 firmware, and run `openspec validate preheat-cold-pan-priority-dwell --strict`. Resolve any failures.
- [x] 3.2 On hardware, under supervision with no batter, run a full preheat from a cold start with preheat bypass OFF and the serial log captured. Verify:
  - 8 s holds while any pan is below 80°C
  - 5 s while all pans are ≥ 80°C and any is below 115°C
  - 3 s once all pans are ≥ 115°C
  - preheat ends, followed by hopper-making, when all pans are ≥ 130°C
  - cooling switches on above 140°C and off at 140°C or at the end of the hold
  - the total preheat time
