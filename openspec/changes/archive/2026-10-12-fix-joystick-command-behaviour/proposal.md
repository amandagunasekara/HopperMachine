# Proposal

## Why

The joystick DOWN command is intended to pause a running machine and joystick UP to resume it, but the pause can take several seconds or behave inconsistently. The current command path can queue repeated STOP requests, while some machine operations do not check for STOP until long blocking work has completed; resuming also needs to preserve the active order and unfinished operation.

## What Changes

- Make joystick DOWN pause a running machine promptly and reliably, without accumulating repeated pause commands from a held direction.
- Make joystick UP resume the paused order and its unfinished operation; when idle, retain its existing local-order start behavior.
- Ensure pause handling stops active relays and PWM and preserves machine progress needed to continue after resume.
- Define consistent handling of pause and resume commands across the status UI, machine states, and blocking operations.
- Before assigning pan identities or reading P0, find a station notch to establish the Station 1 reference.
- During preheating, dwell five seconds at each indexed station position and read the pan at Station 1; any measured pan below 130°C is tracked through timed dwells at both burner stations before its next Station 1 measurement.
- Keep preheating until all four pans have valid readings of at least 130°C.
- Display a latched OLED notification to turn off the manually controlled third burner when at least three pans exceed 130°C.
- Sound a distinct three-beep ready alert after preheating completes and before hopper production begins.

## Capabilities

### New Capabilities

- `machine-pause-resume`: Defines joystick pause/resume behavior and preservation of an in-progress machine operation.

### Modified Capabilities

None.

## Impact

- `src/display_task.cpp`: joystick interpretation, command dispatch, status-screen interaction, and third-burner warning.
- `src/machine_task.cpp`: pause/resume state handling, command servicing during machine operations, relay shutdown, and progress retention.
- `include/shared.h`: shared command or state definitions if required by the implementation.
- Tests: add or update checks for command semantics, pause responsiveness, and resuming the interrupted operation.
