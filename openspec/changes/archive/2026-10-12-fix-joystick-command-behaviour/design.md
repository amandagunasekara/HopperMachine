# Design

## Context

See `proposal.md` for motivation and `specs/machine-pause-resume/spec.md` for the behavior contract.

The display task samples joystick input every 50 ms. Status-screen DOWN previously submitted `STOP` after a movement delay, and a held direction could submit another command every 350 ms. Commands share an eight-entry FIFO queue with other machine commands. The machine task checked STOP in some motion and wait loops, but `moveLidTo` and the relay sequence ran synchronously without servicing pause requests. The relay sequence alone contains fixed waits totaling 6.3 seconds. The existing pause helper requested stepper stops but did not run the steppers while paused, and the STOP check could return to its caller as an abort after a successful resume.

The per-cycle temperature-check setting previously also gated the four-pan preheating sequence. Hardware test logs showed `TempCheck=OFF`, which bypassed preheating entirely. The pans rotate while the cooker stations remain fixed. Station 1 is the pour unit without a cooker; Stations 2 and 3 have the regular cookers; Station 4 is hopper removal, with an optional burner that the operator may turn on during preheat. The operator will position physical pan P0 at Station 1 before starting, establishing the pan identity reference for the rotation.

## Goals / Non-Goals

**Goals:**

- Make pause signaling independent of FIFO backlog and held-direction repeat.
- Service pause and resume requests throughout long machine operations.
- De-energize relays and PWM promptly, stop moving axes in a controlled manner, and resume the unfinished operation.
- Interpret UP according to machine state: resume an order when paused or pause-pending; place a local order only when idle.
- Always run preheating before production; keep the temperature-check setting scoped to per-cycle temperature validation and cooling behavior.
- Track the four pans through carousel rotations, dwell five seconds at every indexed station position, and continue preheating until each pan has a valid Station 1 reading of at least 130°C.

**Non-Goals:**

- Change order quantities, machine cycle timing during uninterrupted operation, or the behavior of unrelated menu controls.
- Replace the existing state machine or command queue for unrelated commands.
- Change emergency-stop behavior; it remains distinct from the resumable pause operation.

## Decisions

### Use latched pause/resume requests separate from the general command FIFO

Represent joystick pause and resume intents as dedicated synchronized, latched control requests, rather than repeatedly appending STOP/START commands to `g_cmdQueue`. A request remains observable until the machine task handles it; repeated DOWN samples in one gesture coalesce into the same request. Keep the existing queue for order start and other commands.

When interpreting UP, the display task must distinguish idle from paused and pause-pending states using synchronized machine/control state. Pause-pending must be visible so a quick UP cannot be mistaken for a new local order. Consume or clear each request only as part of a defined machine-state transition, avoiding lost requests at the pause/resume boundary.

**Alternative considered:** Keep using the FIFO and only debounce DOWN. This removes held-input flooding but leaves pause delivery coupled to queue capacity and does not make pause intent explicit during a pending transition.

### Make long machine steps cooperatively pausable

Add a common pause checkpoint that long-running code paths service frequently. Replace long uninterruptible waits with short elapsed-time slices that check requests while preserving the original active duration. Add checkpoints to synchronous lid movement, relay timing, temperature/cooldown waits, and stepper motion. Existing paths that already check commands should use the same pause/resume semantics.

On pause, immediately turn off relays and PWM, then let each moving stepper reach a controlled stop while servicing the pause state. Record the interrupted phase and remaining duration/target as appropriate. After UP, continue from that point; do not return a successful resume as a failed operation or restart the order.

**Alternative considered:** Finish the current blocking operation before pausing. This conflicts with prompt response and permits an energized relay phase to continue for seconds after the operator requests pause.

### Always preheat independently of per-cycle temperature checks

Invoke preheating for every accepted order before entering the production cycle, regardless of the temperature-check setting. Keep that setting's existing role in per-cycle sensor validation and pour verification. This makes the independent purposes clear: preheating establishes pan readiness, while the option disables only the per-cycle checks.

**Alternative considered:** Preserve the existing shared gate. This skips preheating whenever temperature checks are disabled, contrary to the clarified operator expectation.

### Use a temperature-gated rotating preheat cycle

Before assigning pan identities or recording any temperatures, confirm the station notch sensor is stably active or move the carousel until it detects an index. The pan at Station 1 after this confirmation is recorded as P0. Hold the carousel for five active seconds at each indexed position, then advance one notch, so every pan dwells at each station as it rotates. Read and record only the pan at Station 1 during its dwell. Keep cycling until all four pans have valid readings of at least 130°C; missing or below-target readings cannot satisfy the completion gate.

Whenever one or more measured pans are below 130°C, enable targeted routing for each such pan. Complete the full five-active-second dwell at the current carousel index, then advance the cold pan through Station 2/Burner 1 and Station 3/Burner 2, holding five active seconds at each position before it returns to Station 1 for a fresh reading. Track each cold pan's route separately so one or two cold pans both receive the burner dwells, and clear that pan's route only after its fresh Station 1 reading reaches 130°C. Stop further preheat cycling once all four pan readings meet target, avoiding additional unnecessary heating. The carousel is shared, so pans cannot move independently; all pans move when it indexes. Continue forced-air cooling for a pan measured above 145°C. Latch the OLED reminder when at least three known pans exceed 130°C. Preserve cooperative pause/stop handling throughout.

After all four pan readings meet the target, sound a distinct three-beep ready alert before entering hopper production. The active-low buzzer must be turned off if a pause or stop interrupts the alert.

### Remind the operator about the manually controlled extra burner

The firmware has no input that reports whether the optional third burner is on, and it cannot control that burner. Latch the OLED reminder `TURN OFF THIRD BURNER` when at least three measured pans exceed 130°C, and keep it visible through the rest of preheating. Production continues without waiting for operator acknowledgement.

### Separate pause acknowledgement from mechanical settling

A pause request must be serviced within 250 ms of the first DOWN sample, without waiting for the original multi-second operation or fixed delay. Relay and PWM shutdown and the start of controlled axis stopping are immediate actions of the pause response. The machine reports PAUSED only after moving axes have stopped in a controlled manner; the time needed for that mechanical stop depends on axis speed and acceleration.

## Risks / Trade-offs

- [Interrupted relay pulse may need a precise continuation policy] -> Track the remaining phase duration and resume only the unfinished portion; keep relays off while paused.
- [Pause checkpoints can alter timing if elapsed durations are restarted] -> Use elapsed-time accounting and preserve the existing uninterrupted phase durations.
- [Pause/resume requests can race with machine state transitions] -> Keep requests latched and process them through a single machine-task transition path, including the pause-pending state.
- [The physical stop may take longer than request recognition] -> Acknowledge request servicing separately from controlled mechanical settling; validate both on hardware at representative speeds.

## Migration Plan

No persistent data or external API migration is expected. Build and run existing tests, then verify on hardware that joystick gestures are not repeated, pause requests interrupt every long operation, relays/PWM turn off promptly, and UP resumes the same order and operation. Rollback consists of reverting the firmware change; no stored order format changes are planned.
