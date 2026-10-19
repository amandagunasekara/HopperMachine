# Proposal

## Why

Maintenance can be started over paused hopper-making while the lid remains closed and the batter-spreading nozzle is at an unknown position. Rotating the carousel in that condition risks moving pans under a closed lid, and resuming production can leave the next pour sweep starting from the nozzle's arbitrary position.

## What Changes

- Before paused-production maintenance moves the carousel, raise the lid and return the spread axis to its known reference: seek the spread sensor on the CCW return direction and move 200 additional steps past the sensor trigger.
- Treat failure, interruption, or an unverified spread reference or lid-open move as a reason not to start maintenance carousel motion.
- Keep the spread axis at its known reference for the hopper-making restart after maintenance, without changing the retained order or its existing resume point.

## Capabilities

### New Capabilities

### Modified Capabilities
- `machine-pause-resume`: Require the lid and spread axis to be safely positioned before paused-production maintenance rotates the carousel, and preserve that spread-axis reference for the next production pour.

## Impact

- `src/machine_task.cpp`: paused-production maintenance setup, spread-axis reference seeking, and hopper-making restart.
- Tests for the spread-axis reference behavior and maintenance motion interlock; no hardware pins, external APIs, or dependencies are expected to change.
