# Design

## Context

See `proposal.md` for the motivation. The maintenance-over-paused-production path currently skips `moveLidTo(LID_OPEN)` and begins station movement. The normal spread cycle uses the spread sensor on its CCW return pass and travels 200 additional steps after detecting it, then treats that position as software zero. The station and spread steppers use separate pulse pins but share the direction GPIO, so the spread axis must be stationary before carousel motion.

## Goals / Non-Goals

**Goals:**
- Make lid opening and a sensor-derived spread-axis reference prerequisites to paused-production maintenance motion.
- Ensure all setup movement remains interruptible by pause/stop handling and fails closed with the production task still paused.
- Retain the referenced nozzle position through maintenance so hopper-making restart uses the existing station-moving restart path and the next pour starts from the expected position.

**Non-Goals:**
- Change standalone maintenance or cleaning behavior, normal pour sweep direction/count, or the production phase restart policy.
- Change the hardware pin map, mechanical reference offset, order progress rules, or joystick controls.

## Decisions

1. **Verify lid clearance before spread-axis or carousel movement.** The controller's lid-stepper position is authoritative after startup homing. If the lid is already at or above `LID_OPEN`, leave it there; otherwise use the existing stop-aware lid movement to raise it. If the lid cannot be verified open, do not start spread or carousel motion.

2. **Reuse a controller-confirmed nozzle reference; otherwise home from a fresh CCW sensor transition.** Track whether the spread axis is at its initial position, setting it only after the normal return sweep or maintenance reference completes and invalidating it whenever a sweep begins or is interrupted. If the position is unknown, move CCW until a fresh sensor activation (clearing an initially active sensor first), then move 200 additional steps CCW. Bound the search to one revolution. Do not reuse the normal pour's edge detector if its lockout or startup mask can hide the required transition at an arbitrary paused position; use a dedicated stop-aware reference operation with explicit timeout and outcome.

3. **Complete spread referencing before the maintenance carousel loop.** This keeps the spread axis stationary while carousel pulses are issued on the shared direction line. Preserve the established nozzle location across carousel cycles and override exit; do not add a return-to-saved-coordinate move. An unsuccessful or interrupted setup reports failure, issues no maintenance carousel motion, and returns control to the paused production checkpoint.

4. **Keep the existing hopper-making restart sequence.** A separate UP after override exit still restarts at station moving. The new setup changes only the nozzle's physical reference; it does not alter the retained order, completed progress, or the existing station reference behavior.

## Risks / Trade-offs

- [A sensor fault or missed activation could leave maintenance unavailable] → Bound the seek to one revolution, log/report the setup failure, and prohibit carousel movement until a later successful attempt.
- [Stopping at the sensor edge and executing the 200-step offset could be affected by stepper deceleration or interruption] → Record the reference as valid only after the commanded offset completes; keep the operation stop-aware and verify final position on hardware.
- [The lid or spread mechanism may be obstructed or mechanically misaligned] → Abort safely when setup cannot complete and verify lid clearance, sensor direction, and the final offset during hardware testing before use.

## Migration Plan

No persistent data or configuration migration is required. Build and test the firmware, then verify lid-first setup, both initial sensor states, sensor timeout, interrupted setup, and nozzle position across maintenance exit and production restart on the machine. Roll back by reverting the maintenance setup changes if hardware validation fails; retain the existing joystick and production-phase behavior.
