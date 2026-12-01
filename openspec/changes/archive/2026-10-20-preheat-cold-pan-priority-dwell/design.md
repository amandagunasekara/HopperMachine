# Design

## Context

See proposal.md for why the earlier burner-priority and pass-through rules were replaced. `handlePreheatingSequence()` already:
- calls `preheat_control::selectDwellStage()` once at the start of each hold
- uses `dwellMsFor(stage)` for the loop bound and `dwellStageName(stage)` in the logs
- turns forced-air cooling on and off against `MAX_PAN_TEMP_C` on each new sample

The production temperature check (`handleTempCheck`) shares `MAX_PAN_TEMP_C` (145°C) for its own cooling and its 135–145°C pour window.

## Goals / Non-Goals

**Goals:**
- Hold time comes from a single, testable rule: the coldest pan's band.
- Preheat cooling uses 140°C without changing production's 145°C behavior.

**Non-Goals:**
- Changing the completion target (130°C), burner routing, the notch reference, or resume in place.
- Making the bands configurable.

## Decisions

1. **Coldest-pan bands in `preheat_control.h`.**
   - `selectDwellStage(panTemps, panTempKnown)` computes the minimum over all four pans, treating any unknown pan as cold.
   - It returns `COLD` (below 80), `WARM` (80 to below 115) or `HOT` (115 and above).
   - `dwellMsFor` maps these to 8000, 5000 and 3000 ms, and `dwellStageName` returns `cold`, `warm` or `hot`.
   - The boundaries are inclusive at the upper band: exactly 80.0 is WARM and exactly 115.0 is HOT.
   - The index-count and Station 1 pan parameters are dropped, because the bands don't use them. `stationDwellMs(panTemps, panTempKnown)` stays as a thin wrapper.
2. **Remove the earlier stages** (`FIRST_CYCLE`, `BURNER_PRIORITY`, `PASS_THROUGH`, `STANDARD`) and their constants, so no dead path remains. A new session has no readings, so its first holds are naturally 8 s.
3. **Separate preheat cooling limit.** Add `PREHEAT_COOL_TEMP_C = 140.0f`. The preheat loop compares against it. `MAX_PAN_TEMP_C` (from `HOT_TEMP_C`, 145) stays for production. The existing on/off logic already matches the requested behavior: on when above the limit, off when at or below it, and forced off when the hold ends. Only the threshold changes.
4. **Logs.**
   - The summary line describes the bands.
   - Each index line prints `8.0s cold` / `5.0s warm` / `3.0s hot` together with the coldest reading.
   - The cooling lines print 140.

## Risks / Trade-offs

- [One slow pan keeps every hold long, for example 8 s until it reaches 80°C.] → This is the intended behavior: the coldest pan sets the pace.
- [Hot pans can still reach about 150–160°C while sharing burners with a slow pan.] → Cooling now starts at 140°C at Station 1, but it only acts within the hold. That was the operator's choice.
- [Unknown readings, such as a sensor failure on one pan, keep the 8 s hold.] → This is safe; completion also requires valid readings.

## Migration Plan

This is a firmware-only change. Flash it between orders. To roll back, reflash the previous firmware.
