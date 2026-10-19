# Proposal

## Why

After the spread sensor triggers, the nozzle is commanded to 200 extra steps on both the CW pour pass and the CCW return pass. The maintenance nozzle reference uses the same 200-step offset. The operator wants the pour pass to end much closer to the sensor, and the return pass to leave the nozzle closer to the sensor at its initial position.

## What Changes

- **CW pour pass:** after the spread sensor triggers, the nozzle stops **20** steps further CW, down from 200.
- **CCW return pass:** after the spread sensor triggers, the nozzle stops **100** steps further CCW, down from 200. This is the nozzle's initial position for the next pour.
- **Maintenance nozzle reference:** after a fresh CCW sensor activation, the nozzle moves **100** extra CCW steps, down from 200. It then rests at the same initial position as after a normal return pass.
- The single `SPREAD_OVERSHOOT_STEPS` constant is replaced by two named constants, one per direction.
- Not changed:
  - nozzle speed and acceleration, the sensor lockout, and the 3,000-step startup mask
  - plunger timing, the sweep order, and the one-sensor-hit-per-pass rule

  The nozzle still decelerates normally. At full nozzle speed (1850 steps/s at 2500 steps/s²) it needs about 680 steps to stop, so it coasts past the commanded point and then settles back onto it. Only the final rest position moves; the coast itself is unchanged.

## Capabilities

### New Capabilities

- `spread-nozzle-sweep`: the production pour pass (CW) and return pass (CCW) of the batter-spreading nozzle, including where the nozzle stops after each sensor trigger.

### Modified Capabilities

- `machine-pause-resume`: in "Joystick starts maintenance and cleaning with resumable production", the paused-production maintenance nozzle reference offset changes from 200 to 100 CCW steps beyond the sensor activation.

## Impact

- `include/shared.h`: `SPREAD_OVERSHOOT_STEPS` (200) is replaced by `SPREAD_CW_STOP_STEPS` (20) and `SPREAD_CCW_STOP_STEPS` (100).
- `src/machine_task.cpp`:
  - `handleSpreadMoving()` uses the new constants for CW and CCW
  - `referenceSpreadNozzle()` uses the CCW constant
  - the related log lines are updated
- No change to the OLED, configuration menu, EEPROM, the pin map, or preheat.
