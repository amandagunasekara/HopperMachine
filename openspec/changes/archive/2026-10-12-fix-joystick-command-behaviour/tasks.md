# Tasks

## 1. Joystick Control Requests

- [x] 1.1 Add synchronized, latched pause/resume request state separate from the general command FIFO, and verify repeated DOWN samples coalesce while a pending UP remains observable.
- [x] 1.2 Update status-screen joystick handling to issue one control request per direction gesture and choose resume versus local-order start from machine/pause-pending state; verify DOWN held does not repeat and UP while paused does not change order identity, target, or progress.

## 2. Pause State and Progress Retention

- [x] 2.1 Refactor pause handling into a resumable machine-task transition that de-energizes relays/PWM, stops steppers in a controlled manner, and waits for UP without losing the active operation; verify a resumed operation is not treated as aborted or restarted.
- [x] 2.2 Preserve interrupted motion targets, timed-phase remaining duration, and order progress across pause; verify incomplete work is not counted as complete and resume continues the unfinished phase.

## 3. Cooperative Pause Checkpoints

- [x] 3.1 Add pause checkpoints to relay sequencing, lid motion, temperature/cooldown waits, preheating, and active stepper loops; verify requests are serviced before any existing multi-second blocking interval completes.
- [x] 3.2 Convert fixed waits to elapsed-time slices that service pause requests while preserving uninterrupted phase duration; verify existing relay phase timing is unchanged when no pause occurs.
- [x] 3.3 Ensure pause begins handling within 250 ms of the first sampled DOWN, with relays/PWM de-energized and controlled axis stopping started; verify using timestamped input and actuator/state logs.

## 4. Preheating and Regression Verification

- [x] 4.1 Run preheating independently of per-cycle temperature checks, with a five-second dwell at each indexed position and a completion gate requiring all four valid pan readings to reach 130°C; verify the ESP32-S3 build succeeds.
- [x] 4.2 Establish pan identity only after detecting a Station 1 notch; track every pan below 130°C through five-second dwells at both burner stations until a fresh Station 1 reading reaches target, latch the OLED reminder at three pans above 130°C, and preserve forced-air cooling above 145°C.
- [x] 4.3 Sound a distinct ready alert after preheating and before production; ensure cooperative controls leave the buzzer off if interrupted.
- [ ] 4.4 Verify on hardware with `TEMP CHECK` off that a station notch is detected before P0 readings, every indexed position dwells for five active seconds (including while routing cold pans), one or two cold pans continue through the burners, the OLED warning appears at the specified threshold, and production starts only after all four readings reach 130°C and the buzzer alert.
- [ ] 4.5 Add hardware-independent tests for control-request coalescing, pause-pending/resume transitions, preheat thresholds/routing, the warning threshold, and remaining-duration accounting; verify with `pio test -e native`.
- [ ] 4.6 Verify normal idle local-order start, pause/resume during each long operation, retained order progress, and unchanged emergency-stop behavior on hardware.
