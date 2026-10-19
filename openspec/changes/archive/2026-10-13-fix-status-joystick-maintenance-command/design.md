# Design

## Context

See proposal.md - Why. The status handler samples analog X and Y values, but its horizontal maintenance/cleaning dispatch was coupled to a new vertical gesture. The menu's existing right-turn handling maps physical RIGHT to X below the calibrated center. The machine task accepts maintenance commands while idle and at an order-cycle boundary; active motion and timed phases already have cooperative stop/pause checkpoints. To preserve the active order, a user first pauses production; an override runs inside that pause checkpoint. Idle maintenance moves the shared carousel and lid. During a paused-production override, lid motion and production queue advancement are skipped. On the next UP, preheating restarts from initialization and station-notch validation, while hopper-making restarts at station moving; maintenance does not return the carousel to its former coordinate.

## Goals / Non-Goals

**Goals:**
- Make physical RIGHT and LEFT gestures independently detectable and one-shot on the STATUS screen.
- Start maintenance or cleaning from idle, and allow either override while production is paused at a cooperative checkpoint.
- Exit an active override on DOWN into PAUSED, then restart the current production phase on a separate UP gesture.
- Retain order identity, target, and completed progress across overrides; restart preheating from its beginning and hopper-making at station moving.
- Preserve the existing emergency-stop path.

**Non-Goals:**
- Add new maintenance controls.
- Change joystick behavior on the configuration menu.
- Count or discard an interrupted hopper as completed.

## Decisions

- Use the calibrated X-axis polarity already used for RIGHT/LEFT in the configuration menu; track horizontal gesture edges separately from vertical direction edges. This fixes horizontal-only turns without conflating them with UP/DOWN.
- Keep idle override dispatch on the existing command queue. While production is paused, service a queued maintenance/cleaning command inside the existing pause checkpoint so the suspended production call and its continuation remain on the stack.
- While an override is running over a paused production task, make DOWN a mode-exit request: turn off PWM/relays, controlled-stop override motion, return to the outer pause checkpoint, and continue waiting for UP. Ignore UP while the override is active so it cannot restart that override.
- When maintenance runs over paused production, leave the lid and production station queue untouched and continue cycling stations until DOWN; do not cap it at one revolution or any fixed notch count. On DOWN, stop safely without restoring the carousel coordinate or commanding reverse travel. After UP during hopper-making, use the normal station-moving sequence to establish station reference. After UP during preheating, require a fresh sensor transition: if the notch signal is currently active, move until it clears, then continue to a new notch activation. Immediately stop carousel motion at the detected edge and validate the sensor remains active for 50 ms while stationary before assigning P0; if validation fails, continue the bounded search. Idle maintenance keeps its existing lid and station-cycle behavior.
- Keep maintenance over paused production running until DOWN exits it; do not alter the existing idle maintenance cycle.
- Keep this mode-exit behavior separate from emergency stop; emergency stop continues to abort under its existing path.
- Coalesce held horizontal input until neutral, and log sampled X/center values and request outcome for hardware diagnosis.

## Risks / Trade-offs

- [Risk] Maintenance rotates the same carousel used by production, so production could resume from an unvalidated station reference → discard the in-progress phase continuation; re-establish preheating's P0 from a fresh notch transition or begin hopper-making at station moving, without reversing to the old position.
- [Risk] An interruption during a relay or pour phase can leave a partially executed physical action → immediately de-energize outputs, preserve the phase as unfinished, and do not advance completed-order progress.
- [Risk] A DOWN request during a maintenance motion can be mistaken for the production pause or resume → route it to an override-exit branch that stops only the override and leaves the outer production pause pending.
- [Risk] A joystick held RIGHT could retrigger maintenance after returning from the mode → accept one request per gesture and require a neutral sample before re-arming.

## Migration Plan

No data migration or protocol change is required. Flash the firmware, test RIGHT while idle and during active production, and verify the paused-order recovery before using interrupted maintenance in production. Rollback by reflashing the previous firmware.
