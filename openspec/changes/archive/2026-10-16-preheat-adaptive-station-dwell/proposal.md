# Proposal

## Why

Preheating currently holds every carousel index for a fixed five active seconds. On the first rotation the pans are cold, so five seconds per burner station heats them too slowly. Once every pan is well above 100°C, five seconds is longer than needed and stretches preheat time. The station dwell should adapt to the preheat stage so pans heat gradually and preheat finishes sooner.

## What Changes

- Replace the fixed 5-second preheat station dwell with a stage-based dwell, chosen at the start of each carousel index:
  - **First cycle** (the first four indexes, P0–P3 each reaching Station 1 once): **8 active seconds** per index.
  - **Second cycle onward**: **5 active seconds** per index.
  - **Hot stage**: once all four pans (P0–P3) have a valid Station 1 reading above 100°C, **3 active seconds** per index. If any pan's latest reading is 100°C or below, the dwell returns to 5 seconds.
- Preheat serial log messages that hard-code "5s" will report the dwell actually in use.
- No other preheat behavior changes. These stay as they are:
  - fresh-notch P0 reference
  - Station 1 measurement and OLED pan-temperature updates
  - the 130°C completion target
  - cold-pan burner routing
  - forced-air cooling above 145°C, which runs within whichever dwell is active (3, 5, or 8 s)
  - the third-burner reminder
  - the ready alert
  - bypass
  - plain pause/resume and stop behavior
- **Preheat runs only for a new order.** Its purpose is to confirm all four pans are at temperature before hopper-making starts. Today, pressing UP after a maintenance or cleaning override that interrupted preheating restarts the whole preheat from P0. Instead, that session will **resume in place**:
  - Pan readings, burner routes, and the completed index count are kept, so the 8-second first cycle is not repeated.
  - Maintenance rotates the carousel. Each notch it stops at is counted, and on resume the firmware validates a fresh notch and shifts the P0–P3 identities by that count plus one.
  - If the override happened before P0 was established, preheat simply starts from the beginning, because nothing has been recorded yet.

## Capabilities

### New Capabilities

_None._

### Modified Capabilities

- `machine-pause-resume`:
  - "Preheating is independent of per-cycle temperature checks" changes from a fixed five-active-second dwell to the staged 8 s / 5 s / 3 s dwell. It also adds preheat-only-for-a-new-order and resume-in-place after an override.
  - "Joystick starts maintenance and cleaning with resumable production" changes UP after an override from "restart preheating" to "resume preheating in place". It also adds maintenance notch counting.

## Impact

- `include/preheat_control.h`: new pure helpers for dwell selection and for shifting pans and routes by a notch count, plus dwell/threshold constants (host-testable).
- `src/machine_task.cpp`:
  - preheat state moves into a persistent session
  - `handlePreheatingSequence()` gains a resume path
  - `runMaintenanceLoop()` counts notches while preheating is suspended
  - the order loop resumes instead of restarting
  - log text is updated
- `test/test_preheat_control/test_main.cpp`: new unit tests for dwell selection and notch shifting.
- No change to the OLED or display task, the configuration menu, persisted settings, or the pin map.
