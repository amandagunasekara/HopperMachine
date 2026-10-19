# Tasks

## 1. Setting and Helpers

- [ ] 1.1 Create `include/plunger_control.h` with:
  - the tag constant and `DEFAULT_CCW_PWM_DROP = 40`
  - `encodeDrop`, `isValidSetting`, `dropValue`, `normalizeSetting`, `increaseDrop`, `decreaseDrop`
  - `ccwPwm(cwPwm, drop)`, per design.md Decisions 1–2

  Add `test/test_plunger_control/test_main.cpp` covering:
  - 150/40 → 110, 150/150 → 0, 100/120 → 0, and 0/0 → 0
  - clamping at 0 and 255
  - an invalid tag, including 0x00000000 and 0xFFFFFFFF, → 40
  - an encode/decode round trip

  Verify the test file compiles with `-Wall -Wextra` and passes where a host compiler is allowed.
- [x] 1.2 Add `uint32_t ccwPwmDropSetting` to `Parameters` in `include/shared.h`, after `preheatBypassTag`. In `src/main.cpp`, set it to the encoded default for factory settings, and normalize and persist a missing or invalid value with a log line. Verify the `static_assert` still holds and the firmware builds.

## 2. OLED Menu

- [x] 2.1 Set `SETTING_COUNT` to 10 in `include/configuration_menu.h`, and update the expected counts and indexes in `test/test_configuration_menu/test_main.cpp` (SAVE 10, BACK 11, ENTRY_COUNT 12, wraparound, and viewport). Verify the test file compiles.
- [x] 2.2 In `src/display_task.cpp`:
  - add `case 9` to `handleRightTurn` / `handleLeftTurn` using `increaseDrop` / `decreaseDrop`, with `[Menu RIGHT/LEFT] CCW PWM Drop -> N` logs
  - add `CCW PWM DROP: %d` to `drawMenuEntry`
  - update the header comment and the "row 0 to 8" doc comments

  Verify the firmware builds, and that the BACK snapshot/restore covers the new field because it copies the whole `Parameters` struct.

## 3. Pour Sequence

- [x] 3.1 In `src/machine_task.cpp`:
  - add `localCcwPwmDrop`, filled from the decoded setting in `refreshParams()`, and include it in the `[Params Refreshed]` log
  - in `handleSpreadMoving()`, compute `ccwPwm` once at pour start, start the plunger at that value after the CCW `moveTo`, log it, and keep the existing `writePlungerPwm(0)` after the pass and on stop paths

  Verify that a drop ≥ PLUNGER_PWM leaves the CCW plunger write at 0, and that the firmware builds without new warnings.

## 4. Verification

- [ ] 4.1 Run the full native test suite on CI or an allowed machine, build the ESP32-S3 firmware, and run `openspec validate ccw-plunger-pwm-drop --strict`. Resolve any failures.
- [ ] 4.2 On hardware, under supervision with no batter, verify:
  - the first boot after flashing logs the migrated default of 40, and other settings are unchanged
  - CCW PWM DROP is reachable, editable, saved by SET & SAVE, and discarded by BACK
  - with PLUNGER_PWM 150 and drop 40, the plunger runs during the CCW pass, and the log shows `CCW plunger PWM = 110`
  - with drop 150, the plunger stays off during the CCW pass
  - a pause during the CCW pass stops the plunger, and resume restores it
