# OLED Cycle Countdown Specification

## Purpose

Defines how the OLED status screen shows how much of the current production cycle is left.

## Requirements

### Requirement: OLED status screen counts down the active cycle window
The main OLED status screen MUST show a cycle countdown row directly above the upper batter-sensor row.

While a production cycle window is active, the row MUST show:
- the remaining active cycle time in whole seconds, rounded up
- the configured cycle length for that window

The countdown MUST start at the configured cycle length when the cycle window begins (when the pan lid closes). It MUST decrease continuously through the temperature check, pour, spread, and dwell phases, and MUST reach zero when the window ends. Time spent paused MUST NOT reduce the countdown. When no cycle window is active, the row MUST show a placeholder instead of a number. The existing status rows and navigation footer MUST remain visible.

#### Scenario: Countdown runs through a cycle
- **WHEN** the cycle time is 15 s and the pan lid closes to start a cycle window
- **THEN** the OLED shows `CYCLE: 15s / 15s` and the remaining seconds decrease once per second through the pour, spread, and dwell, until the window ends

#### Scenario: Countdown freezes during pause
- **WHEN** the operator pauses production with 8 s remaining in the cycle window and resumes 30 s later
- **THEN** the OLED keeps showing 8 s remaining while paused, and after resume it counts down from 8 s

#### Scenario: No active cycle window
- **WHEN** the machine is idle, moving the carousel between windows, or has just restarted or stopped production
- **THEN** the cycle row shows `CYCLE: --`

#### Scenario: Status rows remain readable
- **WHEN** the status screen shows a fault with the cycle row present
- **THEN** the sensor rows, banner, fault message, and navigation footer are all visible without overlapping
