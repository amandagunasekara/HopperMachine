# Design

## Context

In the production loop (`src/machine_task.cpp`), the cycle window starts when the lid closes (Step 3): `windowStartTime`, `pauseTotalAtWindowStart` and `targetWindowMs = localCookTime`. Steps 4 (temperature check and cooldown), 5A (relay sequence), 5B (CW and CCW spread) and 6 (dwell until the window ends) all run inside that window. Step 6 only waits for whatever time is left, so a long Step 4 pushes the window end later.

The Step 4 cooldown in `handleTempCheck` is `while (panTemp > MAX_PAN_TEMP_C)`, polling every `COOLDOWN_POLL_MS` (250 ms). Its only exits are reaching the target, sensor loss (pour skipped) and a stop request. It has no time limit.

Measured timings: relay sequence plus both pour passes take about 15 s. The relay sequence alone is 3 s air + 2 s gap + oil feed + 1 s release ≈ 6.5 s. The temperature check typically takes about 3 s, and up to about 4 s with retries.

`MIN_PAN_TEMP_C` and `MAX_PAN_TEMP_C` are the only source of the pan limits (decided 2026-10-23). Operators may tune them, so this change does not depend on their values: every check, log line and cooldown target reads the constants, and the budget reads the cycle time. At the time of writing they are `135.0f` and `145.0f` (the maximum was lowered from `200.0f` on 2026-10-23).

**Window start moved (decided 2026-10-23):** the cycle window now starts when Step 1 detects the stopping station notch, not when the lid closes. Its length is still `localCookTime`. Settling and lid close count against the window, so the second nozzle pass has to end within the cycle time measured from the notch. Step 6 still waits until the window ends, so every cycle has the same length. The OLED countdown uses the same window, which changes the `oled-cycle-countdown` requirement (see the delta spec). `handleStationMoving` records `stationNotchMs` and `pauseTotalAtStationNotch` when it stops at the notch, and the production loop publishes the window right after Step 1.

## Goals / Non-Goals

**Goals:**
- Cooldown never pushes the cycle window past the configured cycle time, assuming the pour fits in the reserve.
- No behavior change for pans that are in range, too cold, or reach 145 °C within the budget.

**Non-Goals:**
- Changing the 130/145 °C limits, preheat cooling or the relay sequence.
- Making the pour reserve an operator-editable EEPROM or OLED parameter.
- Adding a hard upper temperature at which the pour is skipped (see Open Questions).
- Changing what the air relay does while the machine is paused.

## Decisions

### D1: Budget is measured from the window start, not from fixed estimates
`budget = targetWindowMs − activeElapsedSince(windowStartTime, pauseTotalAtWindowStart) − POUR_RESERVE_MS`, clamped at 0, computed at the moment the hot reading is accepted.

This matches the operator's formula (`cycle time − (temp check + relay + pour)`), but uses the **actual** temperature-check time instead of an assumed 3 s. Retries that take longer then reduce the cooldown time automatically, instead of overrunning the window.
- *Alternative:* a fixed `cycle time − 18 s`. Rejected because it overruns whenever the temperature check takes longer than 3 s.

### D2: Pour reserve is a single compile-time constant of 15 000 ms
It covers the relay sequence and both spread passes, as measured on the machine. One constant is easy to retune after hardware measurement.
- *Alternative:* `6000 + localOilFeedDuration + SPREAD_ESTIMATE_MS`. More precise for the relay part, but spread time is the larger and less predictable part, so this adds parameters without making the result much more accurate. It can be revisited if logs show the reserve is wrong.
- *Alternative:* EEPROM parameter. Rejected for now because it means menu, storage and migration work for a value that should rarely change.

### D3: Pure helper `include/cooldown_budget.h`
`namespace cooldown_budget { constexpr uint32_t POUR_RESERVE_MS = 15000; uint32_t budgetMs(uint32_t windowMs, uint32_t elapsedMs); bool expired(uint32_t cooldownActiveMs, uint32_t budgetMs); }`. These are header-only and unsigned-safe (no underflow), like `cycle_countdown.h`, and testable with Unity under `test/test_cooldown_budget/`.

### D4: Pass the window to `handleTempCheck` explicitly
Add the parameters `uint32_t windowStartMs, uint32_t pauseTotalAtWindowStart, uint32_t windowMs` instead of reading globals. The call site already has these values. Inside the cooldown branch:
1. Compute `budget` (D1). If it is 0: log "budget zero", keep the relay OFF, fall through to the pour.
2. Otherwise, record `cooldownStart = millis()` and `pauseBase = pausedAccumulatedMs`, switch the relay ON, and loop while `panTemp > MAX_PAN_TEMP_C && activeElapsedSince(cooldownStart, pauseBase) < budget`.
3. On exit, switch the relay OFF and log the outcome (target reached or budget used up), the temperature and the active cooldown time.

Using `activeElapsedSince` means paused time is not counted, which matches the window and satisfies the pause requirement. The deadline is checked every 250 ms poll, so cooldown can run up to about 250 ms past the budget. That is acceptable.

### D5: Budget exhaustion falls through to the pour, not to the cold-pan check
After a budget-exhausted exit, `panTemp` is still above 145 °C. The existing "CASE 2: too cold" check then fails naturally, so `skipPouring` stays false and Step 5 runs. No special case is needed beyond the loop condition.

## Risks / Trade-offs

- **[Risk] Pouring above 145 °C can give a darker or uneven hopper.** → This is a deliberate trade against burning the hoppers on the burners. The budget-exhausted log line records how often it happens and at what temperature. The first 3 s of the relay sequence also use the same air relay (`PIN_RELAY_CLEAN`), which adds some cooling before the batter lands.
- **[Risk] A 15 s reserve that is too short lets the window overrun slightly.** A reserve that is too long wastes cooling time. → Tune `POUR_RESERVE_MS` from the serial timestamps for Step 5A start to Step 5B end. One constant to change.
- **[Risk] With a short cycle time (≤ about 18 s) there is no cooling at all.** → This is intended. It is logged as "budget zero" so operators can see that the cycle time is too short for cooling.
- **[Trade-off] The budget is fixed when cooldown starts.** It is not recomputed during cooldown. This is equivalent, because nothing else uses window time during cooldown, and it is simpler to log.

## Migration Plan

Firmware-only change. Flash and watch the logs during one order with deliberately hot pans. Roll back by reflashing the previous build. No data or EEPROM migration is needed.

## Open Questions

- Should a pan far above the target (for example, ≥ 220 °C) skip the pour instead of pouring hot? This change pours regardless, as requested. If the logs show this is a problem, a separate change can add a ceiling without affecting the budget logic.
