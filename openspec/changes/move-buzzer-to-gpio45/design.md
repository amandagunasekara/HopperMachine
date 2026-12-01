# Design

## Context

See proposal.md (Why). Today the buzzer is defined once in `include/shared.h` (pin 0) and touched at 11 places (10 writes, 1 read-back) with raw `HIGH` / `LOW` literals that encode active-LOW:

| Location | Purpose | Current level |
|---|---|---|
| `src/main.cpp` setup | boot init | `pinMode` OUTPUT, then write HIGH (off) |
| `src/machine_task.cpp` `pauseCheckpoint` (auxiliary path) | silence | HIGH |
| `pauseCheckpoint` snapshot | `buzzerOn = digitalRead(...) == LOW` | reads LOW as on |
| `pauseCheckpoint` silence / restart / restore | silence, re-energize | HIGH, HIGH, LOW |
| `triggerOrderCompleteBeep` | 3 x 400 ms | LOW on, HIGH off |
| `signalPreheatingComplete` | 3 x 150 ms | LOW on, HIGH off (x2) |

Constraints:
- The user asked that no existing identifier be renamed.
- GPIO45 is an ESP32-S3 strapping pin (VDD_SPI voltage select). It has an internal pull-down during reset, and it must read LOW at reset for a 3.3 V flash module to boot.
- The U5 schematic drives the buzzer through a transistor, so GPIO45 HIGH = buzzer on (confirmed by the user).

## Goals / Non-Goals

**Goals:**
- Every buzzer write and read expresses intent ("on" / "off") instead of a raw level, so polarity lives in one place.
- No audible chirp at boot.

**Non-Goals:**
- Changing any alert timing, the pause/stop logic, or the GPIO5 shared DIR line.
- A runtime or build-time switch to support both old (GPIO0, active-LOW) and new boards.

## Decisions

**1. Change the value of `PIN_BUZZER` (0 -> 45); keep its name.**
This meets the "no renames" constraint and leaves every call site's pin argument untouched.

**2. Add two new constants next to `PIN_BUZZER` in `include/shared.h`: `BUZZER_ON = HIGH` and `BUZZER_OFF = LOW`.**
Replace every buzzer `HIGH` / `LOW` literal with these, including the pause snapshot comparison (`== BUZZER_ON`). Adding names is not renaming, and it puts polarity in one place.
- *Alternative: just swap HIGH and LOW at each call site.* Rejected: 11 hand edits with no single source of truth, and a missed one silently inverts one alert. This is the same failure class as the original mismatch.
- *Alternative: a `setBuzzer(bool)` helper.* Rejected for now: it changes call shapes in pause logic for no extra safety over the constants.

**3. Boot order: write `BUZZER_OFF`, then `pinMode(OUTPUT)`, then write `BUZZER_OFF` again.**
On the ESP32 Arduino core, writing the level before enabling the output preloads the output latch, so the pin never glitches HIGH when it becomes an output. The reset pull-down already keeps an active-HIGH buzzer silent from power-on until `setup()`, including the existing 1 s startup delay. No earlier initialization is needed.

**4. Hardware build only; no compatibility flag.**
The only target is the board drawn in the U5 schematic. Older active-LOW/GPIO0 boards are out of scope (see proposal BREAKING note).

## Risks / Trade-offs

- [Buzzer driver pulls GPIO45 HIGH at reset, for example a pull-up on the transistor base or gate] -> the chip selects 1.8 V flash and may not boot. Mitigation: a hardware check task confirms the driver has a pull-down or no pull-up; the bench test covers cold boot.
- [A buzzer write is missed during the edit] -> one alert is inverted (stuck on or silent). Mitigation: a grep task requires that no `PIN_BUZZER` write or read uses a raw `HIGH` / `LOW` literal.
- [Firmware is flashed to an old GPIO0/active-LOW board] -> no buzzer, and GPIO0 floats. Accepted and documented as BREAKING.
- [Reading back an OUTPUT pin with `digitalRead` for the pause snapshot] -> unchanged behavior; the relays already use the same pattern on this core.

## Migration Plan

1. Land the firmware change and build with `pio run`.
2. Verify that `firmware.bin` reflects the edit before flashing (see past VS Code buffer overwrite issue).
3. Flash a board wired to the U5 schematic and run the bench checks in tasks.md.
4. Rollback: revert the commit. The firmware returns to GPIO0 active-LOW, which is only correct on the old wiring.
