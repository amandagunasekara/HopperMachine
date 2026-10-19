# Spec Delta

## ADDED Requirements

### Requirement: Joystick starts maintenance and cleaning with resumable production
The system MUST recognize physical RIGHT and LEFT gestures on the STATUS screen from the calibrated joystick X axis, independently of vertical gesture detection, and accept no more than one request per gesture. RIGHT starts maintenance and LEFT starts cleaning while idle. When either request is made while production is paused at an operation checkpoint, the system MUST run that override without losing the active order identity, target, or completed progress. Paused-production maintenance MUST continue its station cycle without a fixed automatic station-count limit until the operator exits it. During an override, joystick DOWN MUST stop its actuators and moving axes, safely exit the override, and return the machine to PAUSED. A separate joystick UP gesture MUST restart production from the beginning of its current phase: preheating restarts from its initialization and MUST establish P0 only after a fresh station-notch transition has been detected; hopper-making restarts at station moving. If the station sensor is already active when restarted preheating begins, the machine MUST move until the sensor clears, then continue until a new debounced notch activation is detected; the existing active level alone MUST NOT validate P0. Unfinished work MUST NOT be counted as complete. Maintenance MUST NOT rotate the carousel backward to restore its pre-maintenance coordinate; before hopper-making resumes, the machine MUST establish a valid station reference through its normal station-moving sequence.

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

#### Scenario: DOWN exits maintenance or cleaning
- **WHEN** the operator moves the joystick DOWN while maintenance or cleaning is active over a paused production task
- **THEN** the active override's actuators are de-energized and moving axes are controlled-stopped
- **AND** the override exits and the suspended production task remains PAUSED
- **AND** joystick UP during the override does not resume or restart that override

#### Scenario: UP resumes production after override exit
- **WHEN** the override has exited and the suspended production task is PAUSED
- **THEN** joystick UP restarts preheating from its beginning if the pause occurred during preheating
- **AND** joystick UP starts at station moving if the pause occurred during hopper-making
- **AND** after maintenance during hopper-making, the carousel proceeds through the normal station-moving sequence without a backward restoration move
- **AND** no incomplete work is counted as complete and order identity, target, and completed progress are unchanged

#### Scenario: Preheating restart requires a stopped and debounced fresh notch transition
- **WHEN** preheating restarts after maintenance
- **THEN** an already-active notch sensor level is not accepted as sufficient station validation
- **AND** if the sensor is active, the carousel moves until the sensor clears, then detects a new notch activation
- **AND** on a new activation, carousel motion stops at the detected edge before the sensor is debounced for 50 ms while stationary
- **AND** a notch signal that does not remain active for the stationary debounce is not accepted, and the bounded search continues
- **AND** P0 is not assigned from the carousel's unvalidated post-maintenance position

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
