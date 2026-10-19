# Design

## Context

See `proposal.md` for motivation and `specs/machine-pause-resume/spec.md` for the behavior contract. Production currently enters the four-pan preheat loop unconditionally; the OLED renders its dedicated details screen only while the shared machine state is `PREHEATING`. Configuration is stored as a raw `Parameters` struct in EEPROM, and menu changes are staged until the existing SET & SAVE action.

## Goals / Non-Goals

**Goals:**
- Keep the existing preheat path unchanged when bypass is OFF.
- Make bypass explicit, persisted, default-OFF, and safe to load from older EEPROM data.
- Give the operator a clear OLED title during preheating and a short, responsive exit transition.

**Non-Goals:**
- Change pan temperature thresholds, burner routing, preheat movement, or per-cycle temperature checks.
- Remove startup homing or production's normal station movement/notch reference when bypass is enabled.
- Change joystick pause/stop semantics or add another way to persist configuration.

## Decisions

- **Represent the new persisted setting with a tagged integer, not a raw `bool`.** Append a `uint64_t` field to `Parameters` with distinct recognized encodings for bypass OFF and ON. A missing or unrecognized encoding from an older EEPROM image is migrated to OFF and persisted while preserving the other loaded settings. This avoids interpreting arbitrary legacy bytes as a true boolean. Keep the struct within the existing 64-byte EEPROM allocation and verify its size at build time. A plain appended boolean was rejected because old EEPROM contents could be misread as enabled; a separate storage path was rejected because it would split an otherwise single configuration save.
- **Keep bypass at the production preheat gate.** Read the validated setting before entering the preheat loop. With bypass OFF, execute the existing sequence. With bypass ON, skip that entire sequence but continue through the existing order-start path so normal production station movement performs its notch reference before production work.
- **Reuse the configuration menu's staged-edit and explicit-save behavior.** Add the setting to the existing scrollable list and route its adjustment through the same edit-mode logic as the other ON/OFF settings. Do not persist it until SET & SAVE.
- **Use a distinct transient machine state for the exit message.** Append a preheating-exit state rather than inserting one among existing enum values, preserving existing state numeric values. Render the requested exit text while in that state, and hold it for approximately one second using the machine's cooperative control handling. Pause, stop, or fault must interrupt the transition and must prevent production from starting. Show the same transition after successful preheating and after bypass.
- **Use the requested labels in the OLED font's existing compact layout.** Replace the current state-style preheat header with "Pre-Heating Mode". Render "Exiting PRE-HEATING" on the transient state; the one-second duration is an implementation assumption because no duration was specified.

## Risks / Trade-offs

- [Bypass allows production to begin without validated pan temperatures] → Keep the setting OFF by default and after legacy migration, expose it as an explicit saved operator choice, and do not bypass the normal production notch reference.
- [EEPROM struct changes can misread or overwrite existing settings] → Append the tagged field, treat unknown values as OFF, preserve existing members, verify the complete struct fits the EEPROM allocation, and test both legacy and current-format loads.
- [A blocking exit banner could delay pause/stop response] → Use a cooperative timed transition and verify pause, stop, and fault handling during the interval.
- [The longer configuration list can affect scrolling and selection] → Exercise selection, edit, discard, save, and BACK navigation at the new setting and the menu boundaries.

## Migration Plan

On load, accept only the two defined tagged values. If the appended value is absent or invalid, set it to the OFF encoding and commit the migrated configuration without changing other valid settings. New factory defaults also use OFF. No EEPROM erase is required. Firmware rollback after saving the new setting is not guaranteed to preserve the bypass choice in older firmware; older firmware ignores the appended field and retains its previous behavior of always preheating.
