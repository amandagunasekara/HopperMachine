# Proposal

## Why

On hardware (order #78), preheat took about 3.25 minutes. Three pans reached 130°C quickly, but P3 needed two extra carousel laps of about 30 s each. Once all pans passed 100°C, the 3 s hot-stage dwell gave P3 only 3 s at each burner. It then cooled about 2°C during the 3 s wait at Station 1 (131.1→128.9°C, 130.8→129.4°C), so it missed 130°C by about 1°C both times. Meanwhile, every hold for an already-hot pan still cost a full 3 s. The dwell should favor the pans that still need heat and pass quickly over pans that are already done.

## What Changes

- After the first cycle, the per-index dwell is chosen in this order:
  1. **Burner priority, 5 s:** a pan below 130°C is routed to Station 2/Burner 1 or Station 3/Burner 2. This overrides the 3 s hot-stage dwell.
  2. **Pass-through, 1.5 s:** no below-130°C pan is at a burner, and the pan at Station 1 has a valid latest reading of at least 130°C. The 1.5 s hold is enough for a fresh reading, then the carousel advances.
  3. **Hot stage, 3 s:** all four pans' latest readings are above 100°C. This rule is unchanged.
  4. **Standard, 5 s:** every other case. This rule is unchanged.
- The first cycle stays at 8 s for the first four indexes.
- Completion still uses the last Station 1 reading at the end of the dwell. That reading must be at least 130°C for all four pans.
- A pan that reads below 130°C during a pass-through hold is routed to the burners on the next index, as today. That index then gets the 5 s burner-priority dwell.
- Serial logs name the new dwell stages (`burner-priority`, `pass-through`).
- Everything else is unchanged:
  - forced-air cooling above 145°C within whichever dwell is active
  - cold-pan routing
  - the third-burner reminder and the ready alert
  - bypass
  - resume in place after maintenance or cleaning

## Capabilities

### New Capabilities

_None._

### Modified Capabilities

- `machine-pause-resume`: the requirement "Preheating is independent of per-cycle temperature checks" gains the burner-priority and pass-through dwell stages and their precedence over the 3 s and 5 s stages.

## Impact

- `include/preheat_control.h`: dwell selection takes the current Station 1 pan and the burner routes into account. Adds `BURNER_PRIORITY_DWELL_MS` and `PASS_THROUGH_DWELL_MS` constants.
- `src/machine_task.cpp`: `handlePreheatingSequence()` passes the current pan and routes to the selector, and logs the new stage names.
- `test/test_preheat_control/test_main.cpp`: new unit tests for precedence and edge cases.
- No change to the OLED, configuration menu, persisted settings, the pin map, or production cycles.
