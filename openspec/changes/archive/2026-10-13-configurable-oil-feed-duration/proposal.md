# Proposal

## Why

The OLED currently exposes an oil-feed setting only up to 3 seconds, labels it as a delay, and the machine relay sequence does not use the saved value. Operators therefore cannot tell from the display that a change controls actual oil delivery or rely on the selected setting being applied.

## What Changes

- Make the OLED oil-feed setting an explicit relay ON-duration, adjustable from 100 ms to 10,000 ms in 100 ms steps and displayed in seconds so increases and decreases are visible.
- Apply the saved setting to the oil-feed relay pulse in the production sequence, rather than using a fixed duration.
- Preserve parameter-save behavior and bound invalid or legacy values to the supported range before display or use.

## Capabilities

### New Capabilities
- `oil-feed-control`: OLED configuration, display, persistence, and runtime application of the oil relay ON-duration.

### Modified Capabilities

## Impact

- `src/display_task.cpp`: parameter editor limits, displayed label/value, and saved setting behavior.
- `src/machine_task.cpp`: use the configured duration for the oil-feed relay sequence.
- `include/shared.h` and parameter initialization/loading: describe and validate oil-feed duration consistently.
- Tests for duration bounds, increments, display conversion, and relay sequencing.
