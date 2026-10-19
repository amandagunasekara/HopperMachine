# Design

## Context

See proposal.md - Why. Preheating currently has two station-reference paths: maintenance restarts use fresh notch search and stationary debounce, while an ordinary startup may accept an already-active sensor level. That shortcut allows P0 to be assigned before the carousel's Station 1 reference is known.

## Goals / Non-Goals

**Goals:**
- Apply the validated fresh-notch path consistently to the initial preheat start and maintenance restart.
- Publish P0 and begin temperature measurement only after the carousel is stopped and the notch sensor passes stationary debounce.
- Preserve bounded search, cooperative control requests, and existing maintenance-resume behavior.

**Non-Goals:**
- Change the physical pan-loading instruction or station geometry.
- Change preheat temperatures, dwell durations, or burner routing.
- Alter hopper-making resume behavior or maintenance cycling.

## Decisions

- Reuse the established fresh-notch search rather than keep separate cold-start and maintenance paths. The sensor may start active or inactive; the search must first observe a stable clear, then detect a new active edge.
- At the detected edge, stop the carousel before the 50 ms active-level debounce. A sensor that does not remain active while stationary is rejected and the bounded search continues.
- Do not set `activePanIndex` to P0, publish its reference, or begin its dwell until notch validation succeeds. If bounded search fails, preserve the existing explicit fault/failure path rather than falling back to the current position.
- Preserve cooperative pause, stop, emergency-stop, and maintenance-resume behavior during notch search and validation.

## Risks / Trade-offs

- [Risk] A sensor fault or missed notch prevents startup → retain the bounded search and fault rather than proceed with a potentially incorrect pan identity.
- [Risk] Seeking a fresh edge moves the carousel at startup even when it is already over a notch → this is required to distinguish an indexed reference from an arbitrary active sensor level; confirm the motion is safe on hardware.
- [Risk] A behavior change in shared preheat startup could affect maintenance recovery → exercise both cold-start and post-maintenance paths with an empty machine before production.

## Migration Plan

Flash the firmware and verify cold-start notch acquisition and P0 identity with the machine empty. Verify maintenance exit/restart still acquires the same validated reference. Roll back by reflashing the previous firmware if the hardware validation fails.
