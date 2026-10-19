# Proposal

## Why

Operators need a deliberate way to skip the four-pan preheating sequence, and the OLED should clearly identify both active preheating and its transition back to production. The current firmware always preheats before production and labels the details screen only as a state.

## What Changes

- Add a persisted ON/OFF preheating-bypass setting to the scrollable configuration menu, using its existing edit and explicit save interaction.
- When bypass is ON, skip the complete four-pan preheating sequence and continue into normal production, retaining production's normal carousel notch reference.
- When bypass is OFF, preserve the existing preheating sequence and its independence from the per-cycle temperature-check setting.
- Label the preheating details screen "Pre-Heating Mode" and show "Exiting PRE-HEATING" briefly when preheating ends, including when it is bypassed.
- Keep bypass OFF by default, including when loading an existing EEPROM configuration.

## Capabilities

### New Capabilities

### Modified Capabilities

- `machine-pause-resume`: Allow an explicit, persisted preheating bypass while preserving normal production notch referencing and existing preheating behavior when bypass is OFF; specify the preheating and exit OLED labels.

## Impact

- Firmware settings and EEPROM compatibility in `include/shared.h` and `src/main.cpp`.
- Configuration menu navigation, editing, persistence, and OLED rendering in `include/configuration_menu.h` and `src/display_task.cpp`.
- Production preheating entry/exit and machine-state display in `src/machine_task.cpp` and shared state definitions.
- Update the existing `machine-pause-resume` capability requirement that currently mandates preheating before every order.
