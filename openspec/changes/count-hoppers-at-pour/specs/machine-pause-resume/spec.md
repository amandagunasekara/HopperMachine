# Spec Delta

## MODIFIED Requirements

### Requirement: Joystick starts maintenance and cleaning with resumable production
The system MUST recognize physical RIGHT and LEFT gestures on the STATUS screen from the calibrated joystick X axis, independently of vertical gesture detection, and accept no more than one request per gesture. RIGHT starts maintenance and LEFT starts cleaning while idle. When either request is made while production is paused at an operation checkpoint, the system MUST run that override without losing the active order identity, target, or completed progress. Paused-production maintenance MUST continue its station cycle without a fixed automatic station-count limit until the operator exits it. Before any paused-production maintenance axis moves, the system MUST verify the lid is at or above its open position; if not, it MUST raise the lid before moving the spread nozzle. It MUST then verify the batter-spreading nozzle is at its known initial position before beginning carousel movement. If the nozzle position is not verified, the system MUST seek a fresh spread-sensor activation in the CCW direction; if the sensor is active at the start, it MUST first move until the sensor clears. It MUST stop at the detected sensor activation and move 100 additional steps CCW, which is the same initial position the production return pass leaves the nozzle at. The sensor search MUST be bounded to one revolution; if the reference is not established, maintenance MUST NOT rotate the carousel, MUST report the failure, and MUST leave production paused. While this safety setup remains unsuccessful, a joystick UP request MUST NOT resume production; the operator MUST complete a successful maintenance setup first. Carousel movement MUST NOT begin unless both the lid-open position and nozzle reference are verified. During an override, joystick DOWN MUST stop its actuators and moving axes, safely exit the override, and return the machine to PAUSED. A separate joystick UP gesture MUST continue production in its current phase. Preheating that had validated P0 MUST resume the same preheat session in place, as defined by the preheating requirement. Paused-production maintenance MUST count each station notch at which it stops while preheating is suspended. Preheating MUST validate a fresh station-notch transition before its next dwell. Preheating suspended before P0 was validated MUST begin from its initialization. Hopper-making restarts at station moving; when its in-flight station queue is cleared, counted hoppers that were still tracked in that queue MUST be subtracted from the order's completed count, as defined by the order-progress-counting requirements. If the station sensor is already active when resumed or restarted preheating seeks its notch, the machine MUST move until the sensor clears, then detect a new notch activation. On a new activation, carousel motion MUST stop at the detected edge before the sensor is debounced for 50 ms while stationary. A notch signal that does not remain active for the stationary debounce MUST NOT be accepted, and the bounded search MUST continue. The existing active level alone MUST NOT validate the preheat Station 1 reference. After maintenance over hopper-making, the spread nozzle MUST remain at the established initial position so that the subsequent production pour begins from that position. Unfinished work MUST NOT be counted as complete. Maintenance MUST NOT rotate the carousel backward to restore its pre-maintenance coordinate; before hopper-making resumes, the machine MUST establish a valid station reference through its normal station-moving sequence.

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
- **AND** it verifies the spread nozzle's known initial position or completes a fresh sensor reference to the position 100 CCW steps beyond sensor activation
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
- **THEN** hopper-making restarts at station moving without changing the active order identity or target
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
- **AND** no incomplete work is counted as complete, order identity and target are unchanged, and completed progress is reduced only by counted hoppers that were still in flight when the queue was cleared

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
