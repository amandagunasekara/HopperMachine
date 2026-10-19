# Spec Delta

## Purpose

Defines reliable pause and resume controls for an in-progress machine order. Operators can interrupt an active operation without losing order progress, then continue that operation using the joystick.

## ADDED Requirements

### Requirement: Joystick DOWN pauses an active order
The system MUST interpret a joystick DOWN gesture on the status screen as a pause request while an order is active. It MUST accept at most one pause request per gesture, even while DOWN remains held, and MUST begin handling the request within 250 ms of the first DOWN sample without waiting for a multi-second operation or fixed delay to finish.

#### Scenario: Pause during a long machine operation
- **WHEN** the operator moves the joystick DOWN while the machine is performing an operation that would otherwise block for multiple seconds
- **THEN** the system begins its pause response within 250 ms of sampling DOWN, without waiting for that operation's full duration
- **AND** active relays and motor PWM are de-energized as part of the pause response
- **AND** moving axes are brought to a controlled stop before the machine reports itself as paused

#### Scenario: Holding DOWN does not repeat pause commands
- **WHEN** the operator holds the joystick DOWN after a pause request is accepted
- **THEN** the system does not enqueue or process repeated pause requests for that same gesture

### Requirement: Pausing preserves the active order and operation
The system MUST preserve the active order and enough execution progress to continue the interrupted operation after a pause. It MUST NOT discard, restart, or modify the active order as a side effect of pausing.

#### Scenario: Pause interrupts an in-progress operation
- **WHEN** the machine pauses during motion, a timed relay operation, or another active machine step
- **THEN** it retains the order and the unfinished step's continuation point
- **AND** pausing does not count an uncompleted operation as completed

### Requirement: Joystick UP resumes a paused order
The system MUST interpret a joystick UP gesture as resume when an order is paused or a pause is pending. Resuming MUST continue the retained order and unfinished operation without creating a new order or resetting order progress.

#### Scenario: Resume after pause
- **WHEN** the operator moves the joystick UP while the machine is paused
- **THEN** the system resumes the retained order from its unfinished operation
- **AND** it does not overwrite the active order's identifier, target, or progress

#### Scenario: UP while idle starts a local order
- **WHEN** the machine is idle and the operator moves the joystick UP
- **THEN** the existing local-order behavior places and starts an order using the configured local order quantity

#### Scenario: UP while a pause is pending
- **WHEN** the operator moves the joystick UP after requesting pause but before the machine reports itself as paused
- **THEN** the resume request is retained until the pause transition is handled
- **AND** the active order resumes without being replaced by a new local order

### Requirement: Preheating is independent of per-cycle temperature checks
The system MUST run a four-pan preheat sequence before entering the order's repeated production cycle, independently of the per-cycle temperature-check setting. Before assigning the P0 identity or recording its temperature, it MUST detect a carousel notch establishing the Station 1 reference; the operator MUST position physical pan P0 at Station 1 before starting. It MUST dwell five active seconds at each indexed carousel position, then advance one notch. The pan at Station 1 MUST be measured during its dwell, and the measured pan identity and temperature MUST be published. The machine MUST remain in preheating until all four pans have valid Station 1 readings of at least 130°C; unknown readings and readings below 130°C MUST NOT satisfy completion. Existing cooperative pause/stop behavior MUST remain active during notch seeking, dwell, and movement.

#### Scenario: Temperature checks are disabled
- **WHEN** the operator starts an order while per-cycle temperature checks are disabled
- **THEN** the machine still runs the preheating sequence before beginning production cycles
- **AND** it skips only the per-cycle temperature validation controlled by that setting

#### Scenario: Five-second rotating station dwell
- **WHEN** a pan is at Station 1 during preheating
- **THEN** the machine measures it during a five-second active dwell
- **AND** it advances one notch afterward so each pan moves through each station in turn

#### Scenario: Any pan below target is routed to a burner
- **WHEN** one or more measured pans are below 130°C, regardless of how many other pans exceed 145°C
- **THEN** the current carousel index completes its full five-active-second dwell
- **AND** each measured cold pan is tracked separately and indexed through Station 2/Burner 1 and Station 3/Burner 2
- **AND** that pan receives a full five-active-second dwell at each burner position while other pans continue their station dwells
- **AND** its route is cleared only after it returns to Station 1 and a fresh reading is at least 130°C
- **AND** the machine keeps the cold pan out of the production queue

#### Scenario: Pan identity is established at the Station 1 notch
- **WHEN** preheating starts before any pan temperature is assigned
- **THEN** the system confirms an already-active notch or moves until the notch sensor detects a station index
- **AND** only after that index does the system label the pan at Station 1 as P0 and record its temperature

#### Scenario: All pan targets are met
- **WHEN** all four pans have valid readings of at least 130°C at Station 1
- **THEN** the machine sounds a distinct three-beep ready alert
- **AND** after the alert it logs preheat completion and enters the production cycle

#### Scenario: Ready alert interrupted by pause or stop
- **WHEN** pause or stop is requested during the preheat completion alert
- **THEN** the buzzer is de-energized as part of the control response
- **AND** production does not begin until the alert completes and preheating resumes successfully

### Requirement: Remind the operator to turn off the third burner
During preheating, the system MUST latch and display an OLED reminder to turn off the manually controlled third burner when at least three measured pans exceed 130°C. The reminder MUST remain visible for the rest of preheating. The firmware MUST NOT imply that it can detect or switch the burner itself. Forced-air cooling for an individual pan above 145°C MUST remain active.

#### Scenario: Three pans exceed 130°C
- **WHEN** at least three measured pans exceed 130°C during preheating
- **THEN** the OLED displays `TURN OFF THIRD BURNER` for the remainder of preheating
- **AND** the machine continues targeted heating without waiting for operator acknowledgement
