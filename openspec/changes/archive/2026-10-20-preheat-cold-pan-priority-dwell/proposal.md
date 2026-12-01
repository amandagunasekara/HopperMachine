# Proposal

## Why

This change first added burner-priority (5 s) and pass-through (1.5 s) holds on top of the 8 s first lap and the 100°C 3 s rule. Hardware order #115 (2026-10-16) ran those rules as written, but preheat still took more than 4.5 minutes:
- Two pans heated slowly.
- The hot pans that shared the burners with them climbed to 155–160°C.
- Pass-through never applied.

The operator has replaced the hold rules with simple temperature bands, based on the coldest pan, and a lower 140°C cooling limit.

## What Changes

- The per-index preheat hold is set **only** by the coldest pan's latest Station 1 reading, chosen when the hold starts. A pan not measured yet counts as below 80°C.

  | Coldest pan | Hold |
  |---|---|
  | any pan below 80°C | **8 s** |
  | all pans ≥ 80°C, any below 115°C | **5 s** |
  | all pans ≥ 115°C | **3 s** |

- The 8 s first-lap rule, the 5 s burner-priority hold, the 1.5 s pass-through hold, and the 100°C 3 s rule are **removed**.
- Preheat still ends when all four pans have read at least 130°C at Station 1, and hopper-making then starts after the ready alert and exit message.
- **Preheat forced-air cooling** now switches on above **140°C**, down from 145°C. It switches off when the pan at Station 1 reads 140°C or below, or when the hold ends, whichever comes first. It never extends a hold.
- The production temperature check keeps its own 135–145°C window, including its 145°C cooling.
- Unchanged:
  - the P0 notch reference
  - burner routing and its logs
  - the third-burner reminder
  - the ready alert and bypass
  - resume in place after an override (the bands work from the retained readings)

## Capabilities

### New Capabilities

_None._

### Modified Capabilities

- `machine-pause-resume`:
  - "Preheating is independent of per-cycle temperature checks" gets the temperature-band hold and the 140°C preheat cooling, and drops the first-lap, burner-priority, pass-through and 100°C rules.
  - "Remind the operator to turn off the third burner" refers to 140°C preheat cooling.

## Impact

- `include/preheat_control.h`:
  - new constants `COLD_BAND_C` (80), `WARM_BAND_C` (115) and `PREHEAT_COOL_TEMP_C` (140)
  - `DwellStage` becomes `COLD` / `WARM` / `HOT`, and the selector uses the coldest pan
  - the burner-priority, pass-through and first-cycle logic is removed
- `src/machine_task.cpp`: preheat cooling uses `PREHEAT_COOL_TEMP_C`, the dwell summary log is updated, and production's 145°C `MAX_PAN_TEMP_C` is unchanged.
- `test/test_preheat_control/test_main.cpp`: the hold tests are rewritten for the bands.
