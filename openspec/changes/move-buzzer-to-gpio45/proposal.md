# Proposal

## Why

The firmware drives the buzzer on GPIO0, but the U5 KiCad schematic routes the buzzer to GPIO45 and reserves GPIO0 for `IO_ESP_PROG`. If the board is built as drawn, every alert is silent and the firmware toggles the programming line during normal operation. The schematic also drives the buzzer active-HIGH through a transistor, which is the opposite of the firmware's current active-LOW assumption.

## What Changes

- Move the buzzer output from GPIO0 to GPIO45 to match the schematic. The existing firmware pin constant keeps its name; only its value changes.
- Flip buzzer polarity from active-LOW to active-HIGH. Two new named levels ("buzzer on" / "buzzer off") replace the raw HIGH/LOW literals at every buzzer write and read. No existing identifier is renamed.
- Keep the buzzer silent from power-on through firmware initialization. GPIO45 is held LOW during reset, which is "off" for an active-HIGH driver.
- Leave GPIO0 undriven by the firmware so it stays free for programming.
- Keep all existing alert patterns and pause/stop behavior unchanged.

**BREAKING (hardware compatibility):** firmware built from this change will not sound the buzzer on any earlier board that wires an active-LOW buzzer to GPIO0.

**Non-goals**
- No renaming of any existing variable or constant.
- No firmware change for the station/spread stepper DIR line. The code's shared GPIO5 DIR is correct; the missing net is a schematic fix, tracked outside this change.
- No pin constants or behavior for the schematic-only nets BMix_PWM (GPIO36), Relay_A1_MCU (GPIO47) or Sink (GPIO48).

## Capabilities

### New Capabilities
- `buzzer-output`: Which GPIO drives the audible alarm, its active level, its state through boot, and how pause/stop and alerts drive it.

### Modified Capabilities
- (none) The `machine-pause-resume` requirement that the buzzer is de-energized on pause or stop is unchanged; only the electrical level meaning "de-energized" changes, and that is captured in `buzzer-output`.

## Impact

- `include/shared.h`: buzzer pin value 0 -> 45; new buzzer on/off level constants.
- `src/main.cpp`: buzzer initialization at boot.
- `src/machine_task.cpp`: every buzzer write and the pause snapshot/restore read; stale "GPIO 0" comment.
- Hardware: requires the active-HIGH transistor buzzer driver on GPIO45 as drawn on the U5 schematic. That driver must not pull GPIO45 HIGH at reset, because GPIO45 is a strapping pin that selects the flash voltage.
- Pin cross-check report (`HopperMachine_Pin_CrossCheck.pdf`) is out of date for the buzzer row once this change lands.
