# Proposal

## Why

Turning the joystick RIGHT on the STATUS screen did not reliably start maintenance because horizontal input handling was coupled to vertical gesture detection and the X-axis direction mapping was inconsistent with the menu. Maintenance must also be reachable during active production without losing the unfinished order.

## What Changes

- Detect status-screen horizontal joystick gestures independently from vertical gestures, using the calibrated X-axis directions for physical RIGHT (maintenance) and LEFT (cleaning).
- Accept at most one maintenance or cleaning request per gesture and provide clear feedback when a request is accepted or cannot be queued.
- Allow maintenance and cleaning to be started over a paused production operation without unwinding or losing that operation.
- Keep maintenance over paused production running continuously until the operator exits it with DOWN; it MUST NOT stop automatically after a fixed number of stations.
- While either override is active, joystick DOWN exits the override and returns the machine to PAUSED; a separate joystick UP restarts the current production phase from its safe boundary.
- After maintenance, do not rotate the carousel backward to its pre-maintenance coordinate. Restart preheating from its beginning, first moving off any currently active notch signal and validating a fresh notch transition while stationary at the detected edge before assigning P0. Restart hopper-making at station moving, without counting unfinished work as complete.
- Keep the existing emergency-stop behavior distinct and unchanged.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `machine-pause-resume`: Add observable STATUS-screen maintenance and cleaning gesture behavior, including safe override exit and preservation/resumption of the active order.

## Impact

- `src/display_task.cpp`: status-screen X-axis gesture detection, physical direction mapping, request coalescing, mode-specific UP/DOWN behavior, and diagnostic output.
- `src/machine_task.cpp`: cooperative handling of maintenance and cleaning overrides within an active pause checkpoint, controlled mode exit, and phase-specific restart of the retained order after a later run command.
- `include/shared.h` and related control helpers/tests may need a maintenance-request signal separate from the ordinary command queue.
- Hardware verification is needed for gesture direction, interruption latency, actuator shutdown, maintenance operation, and order resume.
