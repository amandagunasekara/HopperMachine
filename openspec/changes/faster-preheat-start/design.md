# Design

## Context

See proposal.md for motivation. Relevant current behavior:
- **Order start** ([machine_task.cpp](../../../src/machine_task.cpp), outer loop):
  - On the first order since power-on, `performHomingAndStandby()` runs to completion.
  - If the upper switch is already engaged, it backs the lid down 1,200 steps and waits 200 ms.
  - It then drives the lid up at 1,000 steps/s (accel 1,500) until the switch, faults after 12 s, waits 200 ms, and calls `moveLidTo(LID_OPEN)`.
  - Only then does preheat (`findFreshStationNotch()`) or production (`handleStationMoving()`) move the carousel.
  - In order #117 the lid took about 9 s before the carousel moved.
- **Lid geometry:** the lid is homed at the top as position 0. `LID_OPEN` is −8,000 and `LID_CLOSED` is −10,550, so open sits 2,550 steps above closed.
- **Existing quirk:** `moveLidTo(LID_OPEN)` right after homing stops immediately on the still-pressed limit switch (`Safety Stop`), so the lid stays at the top. This change doesn't alter that.
- **Carousel loops:** both `findFreshStationNotch()` and `handleStationMoving()` spin `stepper.run()` and call `stopRequested()` on every pass, and each blocks until it finishes.
- **Preheat cooling:** compares against `preheat_control::PREHEAT_COOL_TEMP_C` (140).

## Goals / Non-Goals

**Goals:**
- Preheat cooling at 145°C.
- Overlap the lid homing tail with the carousel's first move, only once the lid is clear.

**Non-Goals:**
- Changing hold times, the finish temperature, or carousel speed.
- Fixing the post-homing `Safety Stop` quirk. It is noted as an open question.
- The production pan window. It lives in `reliable-pan-temp-sensing` task 3.7.

## Decisions

1. **Cooling constant only.** Set `PREHEAT_COOL_TEMP_C = 145.0f`. The preheat loop, its logs, and the "dwell ended" message already use the constant.
2. **Step-driven lid homing.** Turn the blocking homing into a small `LidHomingRun` state machine in `machine_task.cpp`:
   - Phases: `BACKOFF` → `BACKOFF_SETTLE` (200 ms) → `SEEK_SWITCH` → `SWITCH_SETTLE` (200 ms) → `TO_STANDBY` → `DONE`, plus `FAULT`.
   - `begin()` records the start time, whether the switch was engaged, and the start position.
   - `step()` advances one non-blocking increment: it calls `stepperLid.run()`, checks the switch, enforces the 12 s timeout through `setFault("Lid Homing Timeout")`, and times the settles with `millis()` adjusted for pauses.
   - `carouselMayStart()` returns true when at least 2 s of active time has passed **and** either the switch was engaged at start, or `stepperLid.currentPosition() − startPosition ≥ 2550`. Homing drives in the positive direction.

   *Alternative:* a FreeRTOS task for the lid. Rejected because both steppers are owned by the machine task, and cross-task `AccelStepper` use isn't safe.
3. **How the carousel advances the lid.** Add a file-static pointer `activeLidHoming` that is set while homing is in progress. A small `serviceLidHoming()` calls `step()` when the pointer is set, and runs inside the tight carousel loops: `findFreshStationNotch()` (both the motion and the stationary-debounce loops) and `handleStationMoving()`. So the lid keeps stepping at full rate while the carousel moves.

   The order-start code then runs these steps in order:
   1. `begin()`.
   2. A loop of `step()` until `carouselMayStart()`, `DONE`, `FAULT`, or a stop request.
   3. The carousel's first move. It services the lid while it moves.
   4. A blocking finish loop of `step()` until `DONE`.
   5. The first preheat dwell, or the production lid close.
4. **Pause and stop.**
   - The existing `pauseCheckpoint()` already stops and restores a moving lid and carousel (`lidMoving` / `stationMoving` targets). The homing timer uses the existing active-time helper, so a pause doesn't trip the 12 s timeout.
   - Stop, emergency stop, or a fault: the existing abort paths stop both axes. `lidIsHomed` stays false, so the next order re-homes.
5. **Scope gate.** This path is only used when `lidIsHomed` is false. Later orders keep `moveLidTo(LID_OPEN)` followed by the carousel.

## Risks / Trade-offs

- [2,550 steps is a geometric estimate of the clearance needed when the lid starts fully closed.] → It is checked on hardware with the lid fully down before power-on. If 2,550 isn't enough, the constant is raised.
- [Stepping two axes from one loop could slow the carousel or the lid.] → `AccelStepper::run()` is cheap, and both loops already spin without delays. Move times are compared with order #117 on hardware.
- [The saving only applies to the first order after power-on.] → Later orders skip homing anyway. The cooling and the 130°C window apply to every order.

## Open Questions

- Should the post-homing `Safety Stop` quirk, which leaves the lid at the top instead of −8,000, be fixed separately? It doesn't affect this change's safety.
