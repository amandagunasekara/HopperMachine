# Proposal

## Why

When a pan arrives at Station 1 above the 145 °C maximum, production forced-air cooldown has no time limit. It waits until the pan reaches 145 °C, however long that takes. A very hot pan (for example, 200 °C) can push the pour, and so the whole cycle, past the configured cycle time. Because every station is locked to the same cycle window, the hoppers cooking on the burners stay there too long and burn. Cooldown has to fit inside the cycle window so the carousel keeps a constant pace.

## What Changes

- Production cooldown gets a **time budget** taken from the current cycle window:
  `cooldown budget = cycle time − time already used in this window (temperature check) − pour reserve (relay sequence + CW and CCW pour passes)`.
  The pour reserve starts at 15 s, the time measured from the start of the relay sequence to the end of the second nozzle pass.
- Cooldown ends as soon as **either** the pan reaches 145 °C (unchanged) **or** the budget runs out. When the budget runs out, the air relay switches OFF and the batter is poured anyway at the current pan temperature, so the cycle is not delayed.
- If no budget is left when a hot reading arrives (the cycle time is too short, or temperature-check retries used it up), cooldown is skipped and the pour starts at once.
- Pans that cool to 145 °C within the budget (for example, a 160 °C pan that takes about 4–5 s) behave as they do today: cool, pour, then wait out the rest of the window.
- Unchanged: pans below the 130 °C minimum still skip the pour and pass through after the cycle time. Sensor loss during cooldown still switches the relay OFF and skips the pour. Pause time does not use up the cooldown budget.
- New serial log lines: the budget at cooldown start, and whether cooldown ended on reaching the target or on running out of budget (with the pan temperature at pour).

## Capabilities

### New Capabilities
- `production-cooldown-budget`: limits production forced-air cooldown at Station 1 to the time left in the cycle window after reserving time for the relay sequence and pour, and defines what happens when the budget runs out.

### Modified Capabilities
<!-- None in openspec/specs/. The cooldown rules this change bounds are being introduced by the in-progress change `reliable-pan-temp-sensing` (capability `pan-temperature-sensing`, not yet archived). See Impact. -->

## Impact

- **Code:** `src/machine_task.cpp`: `handleTempCheck` (cooldown loop) needs the cycle window's start, length and pause baseline, which the production loop already sets just before Step 4. New pure helper header (for example, `include/cooldown_budget.h`) with a Unity test under `test/`, following the `cycle_countdown.h` pattern.
- **Dependency on `reliable-pan-temp-sensing`:** that change sets the 130–145 °C window (task 3.7 restores `MAX_PAN_TEMP_C` from the current `200.0f` to `145.0f`) and owns the requirement "Cooldown terminates on sensor loss", whose cooldown currently ends only at ≤ 145 °C. This change adds a time-based exit beside it. Implement this change after task 3.7 and archive it after `reliable-pan-temp-sensing`. When that change archives, its cooldown requirement wording should be reconciled with this one.
- **Food quality:** pans that run out of budget are poured above 145 °C. This is a deliberate trade: one hotter hopper instead of burning the hoppers on the burners. Monitor with the new log lines.
- **No changes** to the OLED countdown, telemetry schema, EEPROM parameters or preheat cooling.
