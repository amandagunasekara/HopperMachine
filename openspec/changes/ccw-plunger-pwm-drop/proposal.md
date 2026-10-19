# Proposal

## Why

The plunger only runs during the CW pour pass, at the OLED **PLUNGER_PWM** setting. It is switched off for the whole CCW return pass. The operator wants the plunger to keep pouring during the return pass at a slower speed, and to tune that speed from the OLED without reflashing. They also want a simple way back to today's behavior if it doesn't work out.

## What Changes

- Add one OLED configuration setting, **CCW PWM DROP** (0–255, step 1, default 40). It is edited and saved like the other settings: switch to edit, LEFT/RIGHT to change, then SET & SAVE.
- During the CCW return pass, the plunger runs at **CW PWM − CCW PWM DROP**, and never below 0.
  - Example: PLUNGER_PWM 150 with a drop of 40 runs CCW at 110.
  - A drop equal to or greater than PLUNGER_PWM gives 0, so the plunger stays off during CCW, exactly as today. For example, 150 − 150 = 0.
- The CW pour pass is unchanged and still uses PLUNGER_PWM.
- The plunger stops when the CCW pass settles at its initial position, and on pause or stop, as it does after the CW pass today.
- The setting is stored in EEPROM with a validity tag. Machines with existing saved settings get the default of 40, and leftover bytes in that EEPROM slot are never read as a value.
- Serial logs show the CCW PWM used for each return pass.

## Capabilities

### New Capabilities

- `plunger-pwm-control`: plunger speed during the production pour and return passes, and the OLED setting that sets the return-pass speed.

### Modified Capabilities

_None._ No existing main spec defines plunger speed or this menu row.

## Impact

- `include/plunger_control.h` (new): pure helpers for the CCW PWM calculation and for encoding, validating, and adjusting the tagged setting (host-testable).
- `include/shared.h`: a new tagged `ccwPwmDropSetting` field in `Parameters`. The struct grows from 40 to 48 bytes, within the 64-byte EEPROM limit.
- `src/main.cpp`: factory default and migration of missing or invalid values to 40.
- `include/configuration_menu.h`: `SETTING_COUNT` goes from 9 to 10, so SET & SAVE and BACK move down one row.
- `src/display_task.cpp`: a new row 9, "CCW PWM DROP", with its LEFT/RIGHT handling.
- `src/machine_task.cpp`: `handleSpreadMoving()` runs the plunger at the computed CCW PWM during the return pass.
- Tests: `test_configuration_menu` index expectations, plus a new `test_plunger_control` suite.
- Related in-flight work: `scrollable-configuration-menu-back-navigation` (menu layout) and `reduce-spread-overshoot-steps` (where the CCW pass stops). Neither conflicts. The menu viewport already scrolls, so the extra row stays reachable.
