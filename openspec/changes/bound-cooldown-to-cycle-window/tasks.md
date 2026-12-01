# Tasks

## 1. Prerequisite

- [x] 1.1 Make `MIN_PAN_TEMP_C` and `MAX_PAN_TEMP_C` the single source of the pan limits in production Step 4 (decided 2026-10-23: their values are operator-tunable, so this change does not set them). Replace hardcoded 130/135/145 °C in the Step 4 comments, doc comments and log strings with references to the constants. Verify with `grep -nE "1(30|35|45) ?°?C" src/machine_task.cpp` that no production temperature-check text hardcodes a limit.

## 2. Budget helper

- [x] 2.1 Add `include/cooldown_budget.h` (design D3) with `POUR_RESERVE_MS = 15000`, `budgetMs(windowMs, elapsedMs)` clamped at 0 with no unsigned underflow, and `expired(cooldownActiveMs, budgetMs)`. Verify that the firmware builds with `pio run`.
- [ ] 2.2 Add `test/test_cooldown_budget/test_main.cpp` (Unity, same style as `test_cycle_countdown`). Cover: 25 s window with 3 s elapsed gives a 7 s budget; elapsed + reserve ≥ window gives 0; window shorter than the reserve gives 0; `expired` at exactly the budget and just before it. Verify with `pio test -e native -f test_cooldown_budget`. If native tests are blocked on this machine (Device Guard), record that and check the cases by review. Status 2026-10-23: test written and syntax-checked with the xtensa toolchain; not run (native build blocked by Device Guard on this laptop).

## 3. Cooldown loop

- [x] 3.1 Extend `handleTempCheck` with the window start, pause baseline and window length (design D4), and pass `windowStartTime`, `pauseTotalAtWindowStart` and `targetWindowMs` from the production loop. Verify that it builds and that there is only one call site (`grep -n handleTempCheck src/machine_task.cpp`).
- [x] 3.2 In the cooldown branch, compute the budget when the hot reading is accepted. If the budget is 0, log "budget zero" and go straight to the pour with the relay OFF. Otherwise, loop while above `MAX_PAN_TEMP_C` and the active cooldown time is under the budget, using `activeElapsedSince` with a cooldown-start pause baseline. Keep the existing sensor-loss and stop exits unchanged. Verify by code review against the spec requirements "Cooldown ends at target or budget" and "Existing cooldown exits are preserved", and that it builds.
- [x] 3.3 Add the log lines: at start, the temperature and budget; at end, the outcome (TARGET / BUDGET / BUDGET_ZERO), the temperature and the active cooldown time. Update the `handleTempCheck` doc comment and the Step 4 comment in the loop. Verify that the strings appear in the serial output during the hardware tests below.

## 3b. Window starts at notch detection

- [x] 3.4 Start the production cycle window (and the OLED countdown) when Step 1 detects the stopping station notch, instead of at lid close. Keep the Step 6 dwell to the end of the window. Verify that it builds, and on hardware that the time from the `[Sensor] Station Notch` line to the next lid-open command is about the cycle time, and that `Sweep 2 complete` comes before the end of the window.

## 4. Hardware verification

- [x] 4.1 Hot pan, budget runs out: set the cycle time to 25 s and present a pan well above `MAX_PAN_TEMP_C` (or temporarily lower `MAX_PAN_TEMP_C` for the test). Confirm in the serial log that the budget is about 25 − elapsed − 15 s, that the air relay (GPIO40) goes LOW when the budget is used up, that the pour runs, and that the time from lid close to lid open stays about 25 s.
- [x] 4.2 Warm pan, target reached (about 15 °C above `MAX_PAN_TEMP_C`): confirm the relay goes OFF at ≤ `MAX_PAN_TEMP_C` before the budget runs out, the outcome is logged as TARGET, and the window still ends at about 25 s.
- [ ] 4.3 Edge cases: pause for more than 10 s during cooldown and confirm the budget resumes rather than expiring. Unplug the sensor during cooldown and confirm the relay goes OFF and the pour is skipped. Set the cycle time to 15 s or less and confirm BUDGET_ZERO is logged with no cooling. A cold pan (< `MIN_PAN_TEMP_C`) still skips the pour. Change `MAX_PAN_TEMP_C`, rebuild, and confirm the Step 4 log and cooldown target follow the new value.
- [ ] 4.4 Tune `POUR_RESERVE_MS` from the serial timestamps for Step 5A start to Step 5B end across at least 5 pours. If the time measured on the machine differs from 15 s by more than 1 s, update the constant and the spec value together.
