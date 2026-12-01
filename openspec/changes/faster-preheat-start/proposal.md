# Proposal

## Why

The target is a preheat under 2 minutes. Without preheat mode the pans take about 2 minutes 32 seconds to reach temperature. Order #117 preheated in about 2:07, plus about 9 s of lid homing first on the first order after power-on. Two things still waste time:
- **Preheat cooling at 140°C** pulls heat out of pans that are only waiting for the coldest pan to catch up.
- **The carousel sits idle during lid homing.** Nothing moves the carousel until homing and the lid move have finished.

A related production issue costs more cycles. Preheat ends at 130°C, but production only pours at 135°C or above, so the first pans after preheat are skipped. That window (135 → **130°C**) is being changed in the active `reliable-pan-temp-sensing` change, which owns it.

## What Changes

- **Preheat forced-air cooling switches on above 145°C**, up from 140°C. It still switches off at 145°C or below or when the hold ends, and it never extends a hold. Production cooling also uses 145°C; that is restored under `reliable-pan-temp-sensing`.
- **The carousel starts during lid homing** on the first order after power-on:
  - It starts once homing has run for **2 s** and the lid is clear. The lid is clear when it started at the top (limit switch engaged), or when it has risen at least **2,550 steps**, the distance from closed to open.
  - Applies to the P0 notch search (preheat on) or the first production station move (bypass on).
  - Preheat holds, closing the lid and pouring still wait until lid homing and its standby move have finished.
- Unchanged:
  - the temperature-band holds (8 / 5 / 3 s)
  - the 130°C finish
  - burner routing and the third-burner reminder
  - resume in place
  - orders after the first (lid open first, then the carousel)

## Capabilities

### New Capabilities

- `order-start-homing`: how the first carousel movement may overlap lid homing at order start, and when that is safe.

### Modified Capabilities

- `machine-pause-resume`: in "Preheating is independent of per-cycle temperature checks" and "Remind the operator to turn off the third burner", the preheat cooling limit moves from 140°C to 145°C.

## Impact

- `include/preheat_control.h`: `PREHEAT_COOL_TEMP_C` goes from 140 to 145. The tests are updated.
- `src/machine_task.cpp`:
  - lid homing becomes a step-driven sequence the carousel loops can advance (design.md)
  - a clearance check gates the carousel start
  - the order loop waits for lid homing to finish before the first dwell or lid close
- Expected saving: up to about 7 s on the first order after power-on, plus fewer pours skipped after preheat once the 130°C window lands. Hardware timing is a task.
- Related active change: `reliable-pan-temp-sensing` (production window 130–145°C, task 3.7).
