# Design

## Context

See proposal.md (Why) for the order #78 timing. Today `preheat_control::stationDwellMs(indexCount, panTemps, panTempKnown)` returns 8000, 3000, or 5000 ms using only the index count and the four latest readings. `handlePreheatingSequence()` calls it once at dwell start. It labels the stage by comparing the returned milliseconds, which stops working once two stages share 5000 ms.

The carousel indexes Station 1 → 2 → 3 → 4. With `currentPan` at Station 1, the pan at Station `s` is `(currentPan − (s − 1)) mod 4`. So the pans at Station 2/Burner 1 and Station 3/Burner 2 are `currentPan − 1` and `currentPan − 2`, mod 4. The preheat session already keeps `currentPan` correct across resume-in-place.

The temperature sensor samples every 250 ms. A 1.5 s hold therefore sees about six fresh samples at Station 1.

## Goals / Non-Goals

**Goals:**
- Keep dwell selection pure and host-testable, with the precedence from the spec delta in one place.
- Give logs an unambiguous stage name.

**Non-Goals:**
- Moving more than one notch per index, or skipping stations. The carousel still stops at every notch.
- Changing which reading counts for completion. It stays the last reading of the Station 1 dwell.
- Making the new durations configurable.

## Decisions

1. **Stage enum plus selector.** Add these to `preheat_control.h`:
   - `enum class DwellStage : uint8_t { FIRST_CYCLE, BURNER_PRIORITY, PASS_THROUGH, HOT, STANDARD }`
   - `selectDwellStage(indexCount, panTemps, panTempKnown, stationOnePan)`
   - `dwellMsFor(stage)` and `dwellStageName(stage)`

   New constants are `BURNER_PRIORITY_DWELL_MS = 5000` and `PASS_THROUGH_DWELL_MS = 1500`. `stationDwellMs()` becomes `dwellMsFor(selectDwellStage(...))` with the extra parameter. *Alternative:* keep returning milliseconds. Rejected because both 5000 ms stages would then log as the same stage.
2. **Find burner pans by position and reading, not by route.** The burner-priority check looks at the pans at Station 2 and 3, computed from `stationOnePan`. It fires if either has `panTempKnown && panTemps < TARGET_TEMP_C`. This matches the spec wording, "a pan with a valid latest reading below 130°C at Station 2 or 3". It needs no route-table changes and stays correct after resume. In normal operation it agrees with `panRouteStations`, because a pan is routed exactly when its last Station 1 reading was below 130°C. *Alternative:* read `panRouteStations[] == STATION_2/3`. Rejected because it ties timing to routing bookkeeping. If those ever diverged, timing would silently follow the bookkeeping instead of the temperatures.
3. **Precedence.**

   | Order | Condition | Dwell |
   |---|---|---|
   | 1 | `indexCount < 4` | first-cycle, 8 s |
   | 2 | a pan below 130°C is at Station 2 or 3 | burner-priority, 5 s |
   | 3 | Station 1 pan known and ≥ 130°C | pass-through, 1.5 s |
   | 4 | all four known and > 100°C | hot, 3 s |
   | 5 | otherwise | standard, 5 s |

   Burner priority beats pass-through because burner time is what was lacking in the order #78 log.
4. **Fixed 1.5 s pass-through.** Sampling every 250 ms gives several fresh readings, so there's no need to extend the dwell to wait for a sample. If the sensor is invalid for the whole hold, the existing "No valid sensor sample" path runs. The pan keeps its previous reading, and completion is unaffected because that reading was already ≥130°C. The next lap measures it again.
5. **Integration.** `handlePreheatingSequence()` computes `stage` once at dwell start from `preheatIndex`, the readings, and `currentPan`, then uses `dwellMsFor(stage)` for the loop bound. Both the index log line and the per-route lines print `dwellStageName(stage)`. Cooling, routing, OLED publishing, and pause/stop handling are unchanged.

## Risks / Trade-offs

- [Two pans share the burners. A hot pan next to a cold one gets 5 s instead of 3 s and may climb toward 145°C.] → Forced-air cooling at Station 1 still caps it within the dwell. The pass-through rule shortens later laps once the cold pan is done.
- [A pass-through pan can drift just below 130°C between laps.] → It's measured on every pass, rerouted, and given burner priority on the next index, so completion still requires a fresh reading of at least 130°C.
- [Expected saving isn't measured yet.] → Replaying the order #78 log under these rules gives the following:
  - P3 would have had 5 s, not 3 s, at both burners on laps 4 and 5.
  - The hot pans' Station 1 holds drop from 3 s to 1.5 s.

  That likely removes at least one extra lap, about 30 s, plus about 1.5 s per hot pass. Hardware re-measurement is a task.

## Migration Plan

This is a firmware-only change with no persisted-setting or EEPROM changes. To roll back, reflash the previous firmware.
