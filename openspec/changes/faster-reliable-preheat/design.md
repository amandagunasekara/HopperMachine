# Design

## Context

Preheat runs in `handlePreheatingSequence()` (`src/machine_task.cpp`), with pure helpers in `include/preheat_control.h`. Today:
- `selectDwellStage()` picks an 8, 5 or 3 s hold from the coldest of the four pans' latest readings, treating unknown readings as cold.
- During a hold, every new valid sample overwrites `panTemps[currentPan]`, including samples taken just after the carousel stops.
- Completion and cold-pan routing compare against `TARGET_TEMP_C = 130`. Production uses `MIN_PAN_TEMP_C = 135`, a `static const` in `machine_task.cpp`.
- `PreheatSession` holds each pan's readings, routes, `currentPan` and the index count. It survives overrides, so preheat resumes in place.

**Carousel layout.** When pan `s` is at Station 1, pan `s−1` is at Station 2 (Burner 1), `s−2` at Station 3 (Burner 2) and `s−3` at Station 4 (Burner 3), all mod 4. Pan `p` reaches Station 1 after `k = (p − s + 4) mod 4` advances.

**Wet-run data (2026-10-27):**
- a move between stations takes about 4.87 s (acceleration-limited, hard stop at the notch)
- the sensor samples every 250 ms
- pans heated at 0.40–0.73 °C/s, with no slowdown when holds were shorter

## Goals / Non-Goals

**Goals:**
- Least active time to bring all four pans to the production minimum, finishing only on measured, settled readings.
- A fixed-hold fallback, so the new behavior can be A/B tested and reverted with one constant.
- Comparable runs, through a summary log line.

**Non-Goals:**
- Carousel speed or acceleration, a keep-warm IDLE state, burner or lid changes.
- Preheat cooling limits (owned by `faster-preheat-start`) and the third-burner reminder threshold, which stays at 130 °C as its spec requires.

## Decisions

### D1: One shared minimum pan temperature
Add `include/pan_temp_limits.h` with `constexpr float MIN_PAN_TEMP_C` and `MAX_PAN_TEMP_C`. Remove the `static const` copies from `machine_task.cpp`. In `preheat_control.h`, set `TARGET_TEMP_C = MIN_PAN_TEMP_C − TARGET_OFFSET_C` with `TARGET_OFFSET_C = 5` (decided 2026-10-29), so completion, `hasColdPan()` and routing follow the production minimum. The offset keeps preheat short; Temp Check still guards every pour at the full minimum. The third-burner reminder gets its own `REMINDER_TEMP_C = 130.0f`, so its specified 130 °C threshold doesn't move.

### D2: Hold mode switch
Add `enum class HoldMode { FIXED, ADAPTIVE }` and `constexpr HoldMode HOLD_MODE = HoldMode::ADAPTIVE`.
- `FIXED` keeps today's `selectDwellStage()` / `dwellMsFor()` (8/5/3 s by the coldest pan).
- Both modes share D1, the settle rule (D5) and the summary log (D6).
- The spec describes ADAPTIVE. If the A/B run (task 4.2) shows FIXED is faster, switch the constant and the spec together.

### D3: Per-pan reading time and learned rate
Add to `PreheatSession`:
- `activeStartMs` and `pauseBaseline`: the session clock is `activeElapsedSince(activeStartMs, pauseBaseline)`, so pauses and overrides (which run inside the pause loop) are excluded.
- per pan: `readAtMs` (session clock at its last settled visit reading), `visitTemp`, `visitKnown` and `rateCps` (default 0.6).
- `lastMoveMs` (active duration of the last advance; default 4870).

At the end of each hold with a settled reading:
1. `rateCps[p] = learnedRate(visitTemp, readAtMs, newTemp, nowMs)`
2. then store the new visit reading and time.

`learnedRate` returns the default when `dt < 1 s` or the slope is ≤ 0 (for example after preheat cooling at Station 1), and clamps to at most 3 °C/s. Everything is kept on resume. `startPreheatingSession()` resets it.

### D4: Adaptive hold (pure helper)
`uint32_t adaptiveHoldMs(temps, known, readAtMs, rates, stationOnePan, nowMs, moveMs)` in `preheat_control.h`, with `MEASURE_DWELL_MS = 1000`, `MAX_ADAPTIVE_HOLD_MS = 8000` and `TARGET_MARGIN_C = 2.0`:
1. Any pan unknown → `MEASURE_DWELL_MS` (survey lap).
2. For each pan `p` with `temps[p] < TARGET_TEMP_C`:
   - `k` = advances until `p` reaches Station 1. If `k == 0` (the pan is at Station 1, no burner) → return `MEASURE_DWELL_MS`.
   - `tNext = MEASURE + k·(moveMs + MEASURE)`: time until its next reading if every hold is minimal.
   - `pred = temps[p] + rate·(nowMs − readAtMs[p] + tNext)/1000`.
   - `need = TARGET + MARGIN − pred`. If `need ≤ 0`, the pan will be hot at its next measurement.
   - `extra = need/rate·1000`. If `extra > k·(MAX − MEASURE)`, it can't finish this lap → return `MEASURE_DWELL_MS`.
   - `maxExtra = max(maxExtra, extra)`.
3. Return `MEASURE + min(maxExtra, MAX − MEASURE)`.

The hold is recomputed at every stop, so extra time is spread over the remaining stops as predictions update. Holding only pays off when it saves a whole lap, which is why step 2 returns the measure hold whenever the finish can't happen this lap. Pans keep heating while the carousel moves, so short holds otherwise cost nothing.

### D5: Settled reading and bounded extension
In the hold loop, a sample updates `panTemps[currentPan]`, routing and cooling only if it's valid, new, and `activeElapsedSince(holdStart, …) ≥ SETTLE_MS (500)`. The loop ends when `holdComplete(elapsed, dwellMs, settled)` returns true:
- `elapsed ≥ dwellMs && (settled || elapsed ≥ MAX_MEASURE_HOLD_MS (3000))`

So a 1 s hold waits up to 3 s for a settled reading, and longer holds are unaffected. Cooling still never extends a hold beyond this rule.

### D6: Summary log
Just before the ready alert:

`[PRE-HEAT Summary] mode=<adaptive|fixed> active=<s>s holds=<n> P0=<t>C@<r> ... P3=<t>C@<r>` (r in °C/s)

### D7: OLED preheat timer
The display computes active elapsed time itself, so it keeps counting during blocking moves:
- **Publishing:** the machine task publishes `preheatStartMs` and `preheatPauseBaseMs` (the session clock) when a session starts, `pausedTotalMs` when each pause ends, and `pauseActive` / `pauseStartMs` when a pause begins. `pauseActive` is cleared at session start, because an override can end production from inside the pause loop.
- **Display:** the display uses `cycle_countdown::activeElapsedMs()`, the same helper behind the cycle countdown, and prints `PREHEAT TIME: m:ss` at y=70, under `CHECKING PAN` (y=60) and above the third-burner reminder (y=82).

## Risks / Trade-offs

- **[Risk] Pans may heat better when held still over a flame.** If so, adaptive short holds would be slower. → A/B run (task 4.2); revert by setting `HOLD_MODE = FIXED`.
- **[Risk] A rate estimate is wrong** (one noisy reading). → Margin of 2 °C, rate clamped, default when the slope is non-positive. A wrong prediction costs at most one extra lap and never ends preheat early (completion is measured).
- **[Risk] Burner 3 (Station 4) is switched off** after the reminder. → Learned rates fall, and predictions adapt on the next reading.
- **[Trade-off] A higher finish temperature (135 °C)** can add a lap compared with 130 °C. It is accepted, so production doesn't skip pans.
- **[Conflict] `faster-preheat-start`** modifies the requirement this change removes. → Whichever change is archived second must be rebased onto the other.

## Migration Plan

Firmware-only, with no EEPROM change. Flash, then run one cold-start order with batter in each mode (A/B) and compare `[PRE-HEAT Summary]` times against each other and against the 2026-10-27 baseline (about 170 s heating loop). Roll back with `HOLD_MODE = FIXED` or by reflashing the previous build.

## Open Questions

- After the A/B run: should the 2 °C margin or the 8 s maximum be tuned? Decide from the logged predictions and actual readings.
