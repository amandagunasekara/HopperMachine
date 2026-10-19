# Design

## Context

See `proposal.md` for motivation. The OLED menu edits `Parameters::oilFeedDelay` in 100 ms steps from 100 to 3000 ms and displays it as milliseconds. EEPROM save-on-select already persists the `Parameters` structure. The machine relay sequence currently energizes `PIN_RELAY_FEED` for a fixed 300 ms; no code currently reads `oilFeedDelay`.

## Goals / Non-Goals

**Goals:**
- Make the existing millisecond parameter represent oil-feed relay ON-duration and consume it from the production relay sequence.
- Keep its existing storage field and unit so saved EEPROM layout remains compatible.
- Keep relay control stop-aware using the existing relay phase helper.

**Non-Goals:**
- Change the feed relay's role/order relative to clean-air and pressure-release phases.
- Change relay polarity, hardware, or OLED menu navigation.
- Introduce a new persistence mechanism.

## Decisions

1. **Reuse the existing `oilFeedDelay` millisecond storage field, clarifying its meaning.** Keeping the field and EEPROM structure layout avoids invalidating stored settings. Retain the 500 ms factory default and 100 ms minimum; change the upper bound to 10,000 ms. Values read outside the valid range are clamped before display and machine use.

2. **Display the value in seconds to tenths.** Format milliseconds as seconds with one decimal place (for example, `0.5s`, `3.0s`, `10.0s`) so every supported joystick increment/decrement is observable on the OLED. Rename the row to `OIL FEED TIME` so it is not confused with a pre-feed delay.

3. **Apply the configured value to `PIN_RELAY_FEED` ON-time.** Read the committed setting into the machine's local parameter cache and pass it as the feed relay phase duration instead of the fixed 300 ms. Keep `runRelayPhase` and its stop-aware wait so pause/stop continues to de-energize relays.

4. **Make parameter updates coherent across tasks.** The existing save path sends `PARAMS_UPDATED`; refresh the machine's cached duration when handling the normal parameter refresh/update flow. Test that the saved value is the one used by the next feed phase.

## Risks / Trade-offs

- [Longer relay activation may dispense more oil than intended] → Enforce the 10-second maximum, display the exact selected duration, and verify relay timing and oil delivery under supervised hardware testing.
- [Existing saved values may be out of the new supported range] → Clamp the loaded value to 100–10,000 ms and persist the corrected value through the existing save mechanism.
- [A delayed or missed save could leave runtime using an older setting] → Preserve the explicit save UX, show the existing unsaved indicator, and apply only the committed parameter.

## Migration Plan

No EEPROM layout migration is required. Existing in-range values retain their millisecond value and become relay ON-duration; existing values above 10,000 ms are bounded before display/use. Build and test menu bounds, displayed tenths, persistence, relay duration, and pause/stop behavior, then verify actual relay ON-time and oil delivery on hardware. Reverting the runtime parameter use restores the previous fixed relay duration without changing stored data.
