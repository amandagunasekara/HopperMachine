# Proposal

## Why

On a fresh machine start, the preheat sequence can accept a station sensor that is already active immediately after lid homing and label the pan currently at the sensor as P0. The carousel has not necessarily been indexed to Station 1, so the first temperature may not belong to P0; a wrong pan reference can propagate into production positioning.

## What Changes

- Require every new preheat run, including the first run after startup, to establish Station 1 by detecting a fresh station-notch transition before identifying or measuring P0.
- Do not treat an already-active notch level or an unvalidated carousel position as a valid P0 reference.
- Retain the fresh-notch stop and stationary debounce behavior already used when restarting preheating after maintenance.
- Keep cooperative pause, stop, emergency-stop, and bounded notch-search failure behavior intact.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `machine-pause-resume`: Require fresh Station 1 notch validation before assigning P0 on all preheat starts, not only after maintenance.

## Impact

- `src/machine_task.cpp`: Initial preheating's station-reference selection and its startup/restart behavior.
- `openspec/specs/machine-pause-resume/spec.md`: The preheat reference requirement and scenarios.
- Hardware verification: Confirm the carousel moves to and stops on a newly detected notch before P0 is published and its temperature is measured.
