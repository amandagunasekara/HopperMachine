# Design

## Context

See proposal.md for motivation. Today `handleSpreadMoving()` calls `writePlungerPwm(localPlungerPWM)` before the CW pass, and `writePlungerPwm(0)` after it. It waits 100 ms, then runs the CCW pass with the plunger off. The pause handler already saves `plungerPwmDuty` and restores it on a plain resume. An override resume restarts hopper-making at station moving, so the pour reruns from the top.

Settings live in `Parameters`, an EEPROM-backed struct that is currently 40 bytes out of 64. `loadParamsFromEEPROM()` only checks the 16-bit signature, so a field added after `preheatBypassTag` reads whatever bytes are already in flash on existing machines. The preheat-bypass setting solved the same problem with a tagged `uint64_t`.

## Goals / Non-Goals

**Goals:**
- One operator setting that can express both today's behavior and the new reduced-speed return pass.
- Safe EEPROM migration with no value invented from leftover bytes.
- Host-testable arithmetic and encoding.

**Non-Goals:**
- Changing CW plunger behavior, nozzle speed, or the sweep stop positions (the latter are covered by `reduce-spread-overshoot-steps`).
- A separate ON/OFF toggle. The operator gets today's flow by setting the drop to at least PLUNGER_PWM.

## Decisions

1. **Store the drop as a tagged `uint32_t`, `ccwPwmDropSetting`.** The upper 24 bits hold the tag `0x435057` ("CPW") and the low 8 bits hold the value. Helpers in `plunger_control.h` handle it:

   | Helper | Purpose |
   |---|---|
   | `encodeDrop(value)` | builds the tagged value |
   | `isValidSetting(raw)` | checks the tag |
   | `dropValue(raw)` | reads the drop; returns 40 if the tag is invalid |
   | `normalizeSetting(raw)` | returns a valid setting, defaulting to 40 |
   | `increaseDrop` / `decreaseDrop` | step by 1, clamped to 0–255 |

   The struct grows to 48 bytes because of `uint64_t` alignment, which is still within 64. `static_assert` already guards the limit. *Alternative:* a plain `int` plus a range check. Rejected because leftover flash bytes could happen to fall inside 0–255 and be accepted as a real setting.
2. **Pure function `ccwPwm(cwPwm, drop)`** returns `cwPwm > drop ? cwPwm − drop : 0` after clamping `cwPwm` to 0–255. The machine task reads `localPlungerPWM` and the decoded drop once per pour and logs `[Spread Cycle 2] CCW plunger PWM = N (CW P − drop D)`.
3. **Plunger on during the CCW pass.**
   - Call `writePlungerPwm(ccwPwm)` right after the CCW `moveTo`, and `writePlungerPwm(0)` after the pass settles; that already happens at today's line `writePlungerPwm(0)` after the loop.
   - The existing `stopRequested()` paths already call `writePlungerPwm(0)`.
   - When `ccwPwm` is 0, the call is a no-op, so behavior matches today exactly.
4. **Menu row appended as index 9**, after PREHEAT BYPASS. `SETTING_COUNT` becomes 10, SET & SAVE moves to 10, BACK to 11, and the entry count to 12. Appending avoids renumbering eight existing switch cases. The scrollable viewport (7 visible rows) keeps it reachable. The label is `CCW PWM DROP: %d`. *Alternative:* insert it right after PLUNGER_PWM. That's more intuitive, but it shifts rows 2–8 in three switch statements and in the tests.
5. **Refresh path.** `refreshParams()` copies the decoded drop into a new `localCcwPwmDrop`, alongside the existing `localPlungerPWM`, and adds it to the `[Params Refreshed]` log.

## Risks / Trade-offs

- [The default of 40 turns the CCW plunger on for every existing machine right after flashing.] → The user chose this value. Batter output during the return pass changes immediately. Set the drop to the PLUNGER_PWM value to keep today's flow, and test with no batter first.
- [The menu now has 10 settings.] → It needs one more scroll step to reach SET & SAVE. The viewport logic is unchanged and covered by tests.
- [The plunger runs while the nozzle coasts past the CCW sensor and settles back.] → This is within the pass by definition. It switches off after the settle.

## Migration Plan

On the first boot after flashing, a missing or invalid tag becomes 40 and is committed once, as preheat bypass did. To roll back, reflash the previous firmware. The extra 8 bytes are ignored by older firmware.
