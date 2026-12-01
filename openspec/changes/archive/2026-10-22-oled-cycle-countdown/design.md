# Design

## Context

See `proposal.md`. In the inner order loop of `machineTask`, each cycle window starts at `windowStartTime` right after the lid closes (Step 3). The window lasts `localCookTime` ms of active time, as measured by `activeElapsedSince()`, which subtracts `pausedAccumulatedMs`. The temperature check, pour, and spread run inside the window, and the Step 6 dwell waits out the rest. `cookTimerMs` is only written during the Step 6 dwell, and the display only reads it in the unreachable `COOKING_WAIT` branch.

## Goals / Non-Goals

**Goals:**
- Show the remaining active time of the whole cycle window, updated at the display's ~20 Hz refresh, including while blocking pour and spread steps run.
- Freeze the countdown during a pause, and match the machine's own pause-adjusted timing.

**Non-Goals:**
- Changing cycle timing, the pause behavior, or the `CYCLE TIME` setting.
- Changing the preheating screen, the menu, or the Pi telemetry.
- Removing the unreachable `COOK:` branch on the progress row.

## Decisions

1. **The display computes the countdown from published window data.** The pour and spread steps block the machine task, so it can't push updates during them. Instead it publishes four values in `SharedData`:
   - `cycleWindowStartMs`
   - `cycleWindowMs` (0 means no active window)
   - `cyclePausedMs`: completed pause time inside the window
   - `cyclePaused` and `cyclePauseStartMs`: an ongoing pause

   The display computes the remaining time locally.
2. **A pure helper (`cycle_countdown::remainingMs`, `displaySeconds`)** handles the arithmetic so it can be unit-tested without hardware. It is unsigned and safe across `millis()` wraparound. Displayed seconds round up, so a 15 s window shows `15s` at its start and reaches `0s` only when the window ends.
3. **The window is cleared** (`cycleWindowMs = 0`):
   - at the top of every inner-loop iteration, which covers a restart's `continue`
   - when the dwell completes
   - after the inner loop exits (stop, fault, or order finished)
4. **Pause bookkeeping goes in the existing pause loop.** At pause start, if a window is active, set `cyclePaused` and `cyclePauseStartMs`. At pause end, add the paused duration to `cyclePausedMs` and clear `cyclePaused`. This mirrors how `pausedAccumulatedMs` is updated, so the display and the machine agree.
5. **Layout.** The new row goes at y=45, between the progress row (y=34) and `SEN1`. The rows below move down: SEN1 to 56, SEN2 to 66, the banner to 77, and the fault lines to 87 and 97. The footer stays at 108/118.

## Risks / Trade-offs

- [Display and machine read `millis()` at slightly different moments] → The difference is at most one 50 ms refresh, well below the 1 s display resolution.
- [Fault and fault-message rows move down] → They still end above the footer (97 + 8 = 105 < 108).
