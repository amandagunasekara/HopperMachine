# Proposal

## Why

Preheating order #101 (2026-10-27 wet run) took about 2 min 58 s from START, and the heating loop itself took about 2 min 50 s across 16 station stops: 96 s of fixed holds and 73 s of carousel movement. The goal is to make preheating as short as possible while it still finishes reliably. The wet run shows where the time goes:

- **Fixed holds wait instead of heating.** Pans heated at about 0.4–0.7 °C/s whether the carousel was holding or moving. In the last lap, with the shortest holds, the cold pans heated fastest (about 0.72 °C/s). Long fixed holds (8 s, 5 s, 3 s) mostly delay the next measurement.
- **The first lap holds 8 s for pans nobody has measured yet.** Unknown pans count as cold, so even already-hot pans get four 8 s holds.
- **The finish waits for a measurement.** Each pan is measured only once per lap, at Station 1. The last cold pan read 115.8 °C one lap and 140.2 °C the next, so it probably passed the target well before preheat could see it.
- **Preheat's finish temperature is a separate hardcoded value.** Preheat ends at a fixed 130 °C, while production pours at `MIN_PAN_TEMP_C` (135 °C now). If the production minimum is tuned, preheat doesn't follow it.

## What Changes

- **Survey lap.** A new preheat session first measures all four pans with short measure holds (1 s, plus the settle rule below), instead of 8 s holds.
- **Custom (adaptive) holds after the survey.**
  - The firmware learns each pan's heating rate from its successive Station 1 readings, with a default of 0.6 °C/s until a pan has two readings.
  - At each stop it predicts each pan's temperature at that pan's next Station 1 measurement, assuming minimum holds.
  - The hold is normally the 1 s measure hold.
  - The hold is extended (up to 8 s at one stop) only when the extra time lets **every** pan still below the target reach the target plus a 2 °C margin at its next measurement in the current lap. That turns a would-be extra lap into a few seconds of holding.
  - Extra time is never added for a pan sitting at Station 1, which has no burner.
- **Reliable finish.** Preheating ends only on real measured readings: all four pans must have a valid, settled Station 1 reading of at least **`MIN_PAN_TEMP_C` − 5 °C** (130 °C now). The finish temperature follows the production minimum whenever it changes (decided 2026-10-29). Pans keep heating on the way into production, and Temp Check catches any pan that is still below the pour minimum. Predictions only choose hold lengths and never end preheat.
- **Settled readings.** A Station 1 reading counts only if it was taken after the carousel had been stopped for at least 0.5 s. A short hold extends, up to 3 s in total, until a settled reading arrives. If none arrives, the pan stays unmeasured until its next lap, as today.
- **Fixed holds kept as a fallback.** One compile-time constant selects the hold mode. *Adaptive* is the default; *fixed* keeps today's 8/5/3 s holds chosen by the coldest pan, so the two can be compared and reverted without other code changes. Both modes use the shared minimum, the settle rule and the summary log.
- **Preheat summary log.** On completion, the firmware logs active preheat time, the number of holds, the hold mode, each pan's final reading and its learned rate.
- **Preheat time on the OLED.** The preheating screen shows `PREHEAT TIME: m:ss` (active time, pauses excluded) under the checking-pan row, so the operator can see the effect of burner adjustments live. The `MIN TARGET` row shows the configured finish temperature instead of a hardcoded 130 °C.
- Unchanged: the fresh-notch P0 reference, resume in place after an override, the burner-routing log lines, preheat cooling above 140 °C (only within a hold, never extending it), the third-burner reminder, the ready alert and the exit message.

## Capabilities

### New Capabilities

### Modified Capabilities
- `machine-pause-resume`: adds the requirement "Display elapsed preheat time". The requirement "Preheating is independent of per-cycle temperature checks" is replaced by "Preheating runs before production with measured, adaptive holds". The new requirement adds the survey lap, custom holds, settled readings, completion at the production pour minimum, and the summary log. Every other preheating rule is carried over unchanged.

## Impact

- **Code:**
  - `include/pan_temp_limits.h` (new): the shared `MIN_PAN_TEMP_C` and `MAX_PAN_TEMP_C`.
  - `include/preheat_control.h`: hold-mode selection, rate learning, the adaptive hold calculation, settle and extension limits, and the finish temperature taken from the shared minimum.
  - `src/machine_task.cpp`: the preheat loop (survey, adaptive holds, settled readings, per-pan reading times, summary log) and its use of the shared limits.
  - `test/test_preheat_control/test_main.cpp`: tests for the new helpers.
- **Expected saving:**
  - If pans heat as well while moving as while held (as the wet run suggests), holds shrink from 96 s to roughly 20–30 s and the last-lap wait mostly disappears.
  - The heating loop is then limited by burner power: about 120 s for a pan starting near 63 °C, against about 170 s today.
  - A hardware A/B run (adaptive against fixed) confirms this before the old behavior is retired.
- **Risk:** if pans heat noticeably better when held still over a flame, adaptive holds would be slower. The A/B run catches this, and switching back is a single constant.
- **Related active changes:**
  - `faster-preheat-start` modifies the requirement this change replaces (preheat cooling 140 → 145 °C, lid-homing overlap). Whichever change is archived second must be rebased onto the other.
  - `reliable-pan-temp-sensing` task 3.7 plans `MIN_PAN_TEMP_C = 130 °C`. This change follows that constant, whatever its value.
  - `skip-preheat-on-quick-reorder` adds a quick-reorder exception (skip preheat within 5 minutes of the last production, when Temp Check is ON) to the requirement this change replaces. Whichever change is archived second must carry that exception into the new requirement.
- **Out of scope:** carousel speed and acceleration during preheat, a keep-warm IDLE state, and burner or insulation changes. These were discussed in explore mode and could be separate changes.
