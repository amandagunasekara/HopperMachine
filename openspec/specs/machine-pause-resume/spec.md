# Machine Pause and Resume Specification

## Purpose

Defines reliable pause and resume controls for an in-progress machine order. Operators can interrupt an active operation without losing order progress, then continue that operation using the joystick.

## Requirements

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
When preheating bypass is OFF, the system MUST run a four-pan preheat sequence before entering the order's repeated production cycle, independently of the per-cycle temperature-check setting. Before assigning the P0 identity or recording its temperature on any preheat start, including the first order after machine startup, it MUST establish the Station 1 reference from a fresh station-notch transition. An already-active notch level MUST NOT by itself validate the carousel position. The operator MUST position physical pan P0 at Station 1 before starting. The carousel MUST stop at the detected notch edge and confirm that the sensor remains active for 50 ms while stationary before publishing P0 or measuring its temperature. If the notch is not validated within the bounded search, the machine MUST fault or otherwise remain out of preheating without identifying or measuring a pan. At each indexed carousel position it MUST dwell for a number of active seconds set by the coldest pan's latest valid Station 1 reading, then advance one notch. A pan with no valid reading yet MUST be treated as below 80°C. The dwell MUST be selected when that dwell begins, as follows:
- **Eight active seconds** while any pan is below 80°C.
- **Five active seconds** while every pan is at least 80°C and any pan is below 115°C.
- **Three active seconds** while every pan is at least 115°C.

The pan at Station 1 MUST be measured during its dwell, and the measured pan identity and temperature MUST be published. The pan's reading at the end of its Station 1 dwell MUST be the reading used for completion and routing. The machine MUST remain in preheating until all four pans have valid Station 1 readings of at least 130°C; unknown readings and readings below 130°C MUST NOT satisfy completion. When all four pans reach 130°C, preheating MUST end and the hopper-making sequence MUST begin. During a dwell, forced-air cooling MUST be on while the pan at Station 1 reads above 140°C, and MUST be switched off as soon as that pan reads 140°C or below or the dwell ends, whichever comes first. Cooling MUST NOT extend a dwell. Existing cooperative pause/stop behavior MUST remain active during notch seeking, debounce, dwell, and movement. Preheating MUST start only as part of starting a new order, and every new order MUST begin a new preheat session. A maintenance or cleaning override MUST NOT start a new preheat session. If an override interrupts preheating after P0 has been validated, joystick UP MUST resume the same session in place:
- It MUST retain each pan's recorded readings, its burner route, and the completed index count.
- Before the next dwell, it MUST validate a fresh station notch, using the same validation as the P0 reference.
- It MUST then identify the pan at Station 1 as the pan that was at Station 1 when preheating was interrupted, advanced by the number of station notches the carousel stopped at during maintenance plus one. That validated resume notch counts as one completed index.

If an override interrupts preheating before P0 has been validated, joystick UP MUST start that preheat session from its beginning. When bypass is ON, the complete four-pan preheating sequence MUST be skipped; normal production station movement and its notch reference MUST still occur before the first production cycle.

#### Scenario: Temperature checks are disabled while preheat bypass is off
- **WHEN** the operator starts an order while per-cycle temperature checks are disabled and preheating bypass is OFF
- **THEN** the machine still runs the preheating sequence before beginning production cycles
- **AND** it skips only the per-cycle temperature validation controlled by that setting

#### Scenario: Eight-second dwell while any pan is below 80°C
- **WHEN** at the start of a dwell any pan's latest reading is below 80°C, or any pan has not yet been measured
- **THEN** every station holds for eight active seconds while the pan at Station 1 is measured
- **AND** the carousel advances one notch afterward so each pan moves through each station in turn

#### Scenario: Five-second rotating station dwell
- **WHEN** at the start of a dwell every pan has a latest reading of at least 80°C and at least one pan is below 115°C
- **THEN** every station holds for five active seconds at that index while the pan at Station 1 is measured
- **AND** the carousel advances one notch afterward so each pan moves through each station in turn

#### Scenario: Three-second dwell once all pans reach 115°C
- **WHEN** at the start of a dwell every pan has a latest reading of at least 115°C and at least one pan is below 130°C
- **THEN** every station holds for three active seconds at that index

#### Scenario: Dwell lengthens again if a pan cools
- **WHEN** a pan's latest reading falls below 115°C or below 80°C after a shorter dwell was in use
- **THEN** the next dwell uses the five-second or eight-second dwell that matches the coldest pan

#### Scenario: Eight-second dwell during the first preheat cycle
- **WHEN** a new preheat session has just established P0 and at least one pan has not yet been measured
- **THEN** every station holds for eight active seconds, because an unmeasured pan counts as below 80°C

#### Scenario: Three-second dwell once all pans exceed 100°C
- **WHEN** every pan's latest reading is above 100°C but at least one pan is below 115°C
- **THEN** every station holds for five active seconds, not three
- **AND** the three-second dwell applies only once every pan is at least 115°C

#### Scenario: Dwell returns to five seconds when a pan drops to 100°C or below
- **WHEN** the three-second dwell has been in use and a pan's latest reading drops to 100°C or below
- **THEN** the next dwell is five seconds if every pan is still at least 80°C, or eight seconds if any pan is below 80°C

#### Scenario: Forced-air cooling within the active dwell
- **WHEN** the pan at Station 1 reads above 140°C during a dwell
- **THEN** forced-air cooling switches on
- **AND** it switches off when that pan reads 140°C or below, or when the dwell ends if the pan is still above 140°C
- **AND** the dwell is not extended to finish cooling

#### Scenario: Preheating runs only for a new order
- **WHEN** the operator starts a new order with preheating bypass OFF
- **THEN** a new preheat session begins with no recorded pan readings, so the first dwells are eight seconds
- **AND** exiting maintenance or cleaning never starts a new preheat session

#### Scenario: Preheating resumes in place after cleaning
- **WHEN** cleaning interrupts preheating after P0 was validated, the operator exits cleaning, and then presses joystick UP
- **THEN** the machine validates a fresh station notch and continues the same preheat session
- **AND** the pan at Station 1 is identified as the pan that was at Station 1 when preheating paused, plus one
- **AND** recorded readings, burner routes, and the completed index count are retained

#### Scenario: Preheating resumes in place after maintenance rotated the carousel
- **WHEN** maintenance interrupts preheating after P0 was validated, the carousel stops at N station notches during maintenance, the operator exits maintenance, and then presses joystick UP
- **THEN** the machine validates a fresh station notch without reverse travel
- **AND** the pan at Station 1 is identified as the interrupted Station 1 pan advanced by N + 1 positions, modulo four
- **AND** each pan's recorded reading and burner route stay with that pan, so the dwell continues from the recorded temperatures

#### Scenario: Override before the P0 reference
- **WHEN** an override interrupts preheating before the P0 notch has been validated and the operator later presses joystick UP
- **THEN** preheating begins from its start with a fresh P0 notch search

#### Scenario: Any pan below target is routed to a burner
- **WHEN** one or more measured pans are below 130°C, regardless of how many other pans exceed 140°C
- **THEN** the current carousel index completes its full dwell
- **AND** each measured cold pan is tracked separately and indexed through Station 2/Burner 1 and Station 3/Burner 2
- **AND** its route is cleared only after it returns to Station 1 and a fresh reading is at least 130°C
- **AND** the machine keeps the cold pan out of the production queue

#### Scenario: Pan identity is established at the Station 1 notch
- **WHEN** preheating starts, including the first order after startup, and before any pan temperature is assigned
- **THEN** the carousel moves until the station sensor clears and then detects a new notch activation, even if the sensor was already active when preheating began
- **AND** carousel motion stops at the new notch edge and the sensor remains active for 50 ms while stationary
- **AND** only after this validation does the system label the pan at Station 1 as P0 and record its temperature
- **AND** a missing or unstable notch does not result in P0 assignment or a pan temperature measurement

#### Scenario: All pan targets are met
- **WHEN** all four pans have valid readings of at least 130°C at Station 1
- **THEN** the machine sounds a distinct three-beep ready alert
- **AND** after the alert it logs preheat completion, shows the preheating exit message, and then enters the hopper-making sequence

#### Scenario: Ready alert interrupted by pause or stop
- **WHEN** pause or stop is requested during the preheat completion alert
- **THEN** the buzzer is de-energized as part of the control response
- **AND** production does not begin until the alert completes and preheating resumes successfully

#### Scenario: Preheating bypass skips the full preheat sequence
- **WHEN** the operator starts an order with preheating bypass ON
- **THEN** the machine skips all four-pan preheating measurements, station dwells, burner routing, and the preheat ready alert
- **AND** it proceeds to normal production without assigning preheating pan identities or temperatures
- **AND** normal production station movement still establishes its station-notch reference before the first production cycle

### Requirement: Configure preheating bypass
The configuration page MUST provide an ON/OFF preheating-bypass setting. It MUST default to OFF for factory settings and for existing saved configurations that do not contain a valid bypass value. The setting MUST use the existing configuration edit interaction: a joystick-switch press enters edit mode, another press exits without saving, and only SET & SAVE persists a change.

#### Scenario: Operator enables and saves bypass
- **WHEN** the operator enters edit mode for preheating bypass, changes it to ON, exits edit mode, and selects SET & SAVE
- **THEN** the saved configuration enables preheating bypass for subsequent production orders

#### Scenario: Unsaved bypass edit is discarded
- **WHEN** the operator changes preheating bypass while editing and exits edit mode without selecting SET & SAVE
- **THEN** the unsaved value is discarded and the persisted bypass setting remains unchanged

#### Scenario: Existing EEPROM settings are migrated
- **WHEN** firmware loads a saved configuration created before the preheating-bypass setting existed, or reads an invalid bypass encoding
- **THEN** it preserves the other valid saved settings
- **AND** it initializes and persists preheating bypass as OFF

### Requirement: Display preheating mode and exit
While the machine is performing the preheating sequence, the OLED details screen MUST be titled "Pre-Heating Mode". After successful preheating or when bypass skips preheating, the OLED MUST display "Exiting PRE-HEATING" for approximately one second before showing the production status. The transition MUST continue servicing pause and stop requests, and production MUST NOT begin while a pause, stop, or fault is pending.

#### Scenario: OLED identifies active preheating
- **WHEN** the machine is performing the four-pan preheating sequence
- **THEN** the OLED details screen displays the title "Pre-Heating Mode"

#### Scenario: OLED identifies preheating exit
- **WHEN** the ready alert has completed successfully or bypass has skipped the preheating sequence
- **THEN** the OLED displays "Exiting PRE-HEATING" for approximately one second
- **AND** the machine continues to respond to pause and stop requests during the message
- **AND** production begins only after the message interval completes without a pending pause, stop, or fault

### Requirement: Remind the operator to turn off the third burner
During preheating, the system MUST latch and display an OLED reminder to turn off the manually controlled third burner when at least three measured pans exceed 130°C. The reminder MUST remain visible for the rest of preheating. The firmware MUST NOT imply that it can detect or switch the burner itself. Forced-air cooling of an individual pan above 140°C MUST remain active within the dwell, as defined by the preheating requirement.

#### Scenario: Three pans exceed 130°C
- **WHEN** at least three measured pans exceed 130°C during preheating
- **THEN** the OLED displays `TURN OFF THIRD BURNER` for the remainder of preheating
- **AND** the machine continues targeted heating without waiting for operator acknowledgement

### Requirement: Joystick starts maintenance and cleaning with resumable production
The system MUST recognize physical RIGHT and LEFT gestures on the STATUS screen from the calibrated joystick X axis, independently of vertical gesture detection, and accept no more than one request per gesture. RIGHT starts maintenance and LEFT starts cleaning while idle. When either request is made while production is paused at an operation checkpoint, the system MUST run that override without losing the active order identity, target, or completed progress. Paused-production maintenance MUST continue its station cycle without a fixed automatic station-count limit until the operator exits it. Before any paused-production maintenance axis moves, the system MUST verify the lid is at or above its open position; if not, it MUST raise the lid before moving the spread nozzle. It MUST then verify the batter-spreading nozzle is at its known initial position before beginning carousel movement. If the nozzle position is not verified, the system MUST seek a fresh spread-sensor activation in the CCW direction; if the sensor is active at the start, it MUST first move until the sensor clears. It MUST stop at the detected sensor activation and move 200 additional steps CCW. The sensor search MUST be bounded to one revolution; if the reference is not established, maintenance MUST NOT rotate the carousel, MUST report the failure, and MUST leave production paused. While this safety setup remains unsuccessful, a joystick UP request MUST NOT resume production; the operator MUST complete a successful maintenance setup first. Carousel movement MUST NOT begin unless both the lid-open position and nozzle reference are verified. During an override, joystick DOWN MUST stop its actuators and moving axes, safely exit the override, and return the machine to PAUSED. A separate joystick UP gesture MUST continue production in its current phase. Preheating that had validated P0 MUST resume the same preheat session in place, as defined by the preheating requirement. Paused-production maintenance MUST count each station notch at which it stops while preheating is suspended. Preheating MUST validate a fresh station-notch transition before its next dwell. Preheating suspended before P0 was validated MUST begin from its initialization. Hopper-making restarts at station moving. If the station sensor is already active when resumed or restarted preheating seeks its notch, the machine MUST move until the sensor clears, then detect a new notch activation. On a new activation, carousel motion MUST stop at the detected edge before the sensor is debounced for 50 ms while stationary. A notch signal that does not remain active for the stationary debounce MUST NOT be accepted, and the bounded search MUST continue. The existing active level alone MUST NOT validate the preheat Station 1 reference. After maintenance over hopper-making, the spread nozzle MUST remain at the established initial position so that the subsequent production pour begins from that position. Unfinished work MUST NOT be counted as complete. Maintenance MUST NOT rotate the carousel backward to restore its pre-maintenance coordinate; before hopper-making resumes, the machine MUST establish a valid station reference through its normal station-moving sequence.

#### Scenario: Physical RIGHT starts maintenance while idle
- **WHEN** the operator turns the joystick physically RIGHT on the STATUS screen while the machine is idle
- **THEN** the system recognizes the calibrated X-axis direction and starts maintenance without requiring an UP or DOWN gesture
- **AND** holding RIGHT does not issue repeated maintenance requests until the joystick returns to neutral
- **AND** the system reports whether the request was accepted or could not be queued

#### Scenario: Physical LEFT starts cleaning while idle
- **WHEN** the operator turns the joystick physically LEFT on the STATUS screen while the machine is idle
- **THEN** the system recognizes the calibrated X-axis direction and starts cleaning without requiring an UP or DOWN gesture
- **AND** holding LEFT does not issue repeated cleaning requests until the joystick returns to neutral

#### Scenario: Override runs from a paused production checkpoint
- **WHEN** the operator requests maintenance or cleaning while the production task is PAUSED at an operation checkpoint
- **THEN** the system runs the requested override while retaining the active order
- **AND** the order identity, target, and completed progress remain unchanged

#### Scenario: Paused-production maintenance raises the lid and references the spread nozzle
- **WHEN** the operator starts maintenance over paused hopper-making, including while the spread nozzle was moving when production paused
- **THEN** the machine verifies the lid is open and, if needed, raises it before moving the spread nozzle
- **AND** it verifies the spread nozzle's known initial position or completes a fresh sensor reference to the position 200 CCW steps beyond sensor activation
- **AND** both positions are verified before the carousel starts moving
- **AND** if the spread sensor is active when referencing begins, the nozzle first moves until the sensor clears before seeking a fresh activation
- **AND** the carousel does not move if either the lid-open move or nozzle referencing fails or is interrupted

#### Scenario: Maintenance does not move carousel without a valid spread reference
- **WHEN** the spread sensor does not produce a fresh activation within one revolution, or the lid cannot reach its open position
- **THEN** maintenance reports that setup failed and does not start carousel movement
- **AND** the paused production task remains paused
- **AND** joystick UP does not resume production until a later maintenance setup verifies both safe positions

#### Scenario: Maintenance resume begins the next pour from the nozzle reference
- **WHEN** the operator exits maintenance over paused hopper-making and later resumes production with joystick UP
- **THEN** hopper-making restarts at station moving without changing the active order or completed progress
- **AND** the nozzle remains at its referenced initial position until the next production pour begins

#### Scenario: DOWN exits maintenance or cleaning
- **WHEN** the operator moves the joystick DOWN while maintenance or cleaning is active over a paused production task
- **THEN** the active override's actuators are de-energized and moving axes are controlled-stopped
- **AND** the override exits and the suspended production task remains PAUSED
- **AND** joystick UP during the override does not resume or restart that override

#### Scenario: UP resumes production after override exit
- **WHEN** the override has exited and the suspended production task is PAUSED
- **THEN** joystick UP resumes the same preheat session in place if the pause occurred during preheating after P0 was validated, and starts preheating from its beginning only if P0 had not yet been validated
- **AND** joystick UP starts at station moving if the pause occurred during hopper-making
- **AND** after maintenance during hopper-making, the carousel proceeds through the normal station-moving sequence without a backward restoration move
- **AND** no incomplete work is counted as complete and order identity, target, and completed progress are unchanged

#### Scenario: Preheating restart requires a stopped and debounced fresh notch transition
- **WHEN** preheating resumes or restarts after maintenance
- **THEN** an already-active notch sensor level is not accepted as sufficient station validation
- **AND** if the sensor is active, the carousel moves until the sensor clears, then detects a new notch activation
- **AND** on a new activation, carousel motion stops at the detected edge before the sensor is debounced for 50 ms while stationary
- **AND** a notch signal that does not remain active for the stationary debounce is not accepted, and the bounded search continues
- **AND** no pan identity is assigned from the carousel's unvalidated post-maintenance position

#### Scenario: Maintenance counts station notches while preheating is suspended
- **WHEN** maintenance runs over preheating that had validated P0
- **THEN** each station notch at which the maintenance carousel cycle stops is counted
- **AND** the count is used once to identify the pan at Station 1 when preheating resumes, then cleared

#### Scenario: DOWN exits maintenance without reverse carousel travel
- **WHEN** the operator moves the joystick DOWN while maintenance is active over paused production
- **THEN** the maintenance actuators and moving axes stop safely
- **AND** the carousel remains at its stopped position until the next run command
- **AND** the machine does not move the carousel backward to the pre-maintenance position

#### Scenario: Paused-production maintenance continues beyond one carousel revolution
- **WHEN** maintenance is started over paused production and the operator has not exited it
- **THEN** the carousel continues the maintenance station cycle without an automatic four-notch or other fixed station-count stop
- **AND** maintenance continues until the operator exits with DOWN

#### Scenario: Emergency stop remains distinct
- **WHEN** the operator issues an emergency stop during production, maintenance, or cleaning
- **THEN** the existing emergency-stop behavior takes precedence and is not converted into an override exit or resumable pause
