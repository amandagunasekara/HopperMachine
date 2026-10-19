# Spec Delta

## MODIFIED Requirements

### Requirement: Preheating is independent of per-cycle temperature checks
When preheating bypass is OFF, the system MUST run a four-pan preheat sequence before entering the order's repeated production cycle, independently of the per-cycle temperature-check setting. Before assigning the P0 identity or recording its temperature on any preheat start, including the first order after machine startup, it MUST establish the Station 1 reference from a fresh station-notch transition. An already-active notch level MUST NOT by itself validate the carousel position. The operator MUST position physical pan P0 at Station 1 before starting. The carousel MUST stop at the detected notch edge and confirm that the sensor remains active for 50 ms while stationary before publishing P0 or measuring its temperature. If the notch is not validated within the bounded search, the machine MUST fault or otherwise remain out of preheating without identifying or measuring a pan. At each indexed carousel position it MUST dwell for a staged number of active seconds, then advance one notch. The dwell for an index MUST be selected when that dwell begins. The first applicable rule below MUST apply:
- **Eight active seconds** for the first preheat cycle, which is the first four indexes after the P0 reference, while P0, P1, P2, and P3 each reach Station 1 for the first time.
- **Five active seconds (burner priority)** for a later index when any pan with a valid latest reading below 130°C is at Station 2/Burner 1 or Station 3/Burner 2.
- **One and a half active seconds (pass-through)** for a later index when no such pan is at Station 2 or Station 3 and the pan at Station 1 has a valid latest reading of at least 130°C.
- **Three active seconds** for a later index when all four pans have valid Station 1 readings strictly above 100°C.
- **Five active seconds** for every other later index.

The three-second dwell MUST stop applying, and the five-second dwell MUST resume, whenever any pan's latest valid reading is 100°C or below and neither the burner-priority nor the pass-through rule applies. The pan at Station 1 MUST be measured during its dwell, including a pass-through dwell, and the measured pan identity and temperature MUST be published. The pan's reading at the end of its Station 1 dwell MUST be the reading used for completion and routing. The machine MUST remain in preheating until all four pans have valid Station 1 readings of at least 130°C; unknown readings and readings below 130°C MUST NOT satisfy completion. Forced-air cooling of a pan above 145°C MUST operate within whichever dwell is active. Existing cooperative pause/stop behavior MUST remain active during notch seeking, debounce, dwell, and movement. Preheating MUST start only as part of starting a new order, and every new order MUST begin a new preheat session. A maintenance or cleaning override MUST NOT start a new preheat session. If an override interrupts preheating after P0 has been validated, joystick UP MUST resume the same session in place:
- It MUST retain each pan's recorded readings, its burner route, and the completed index count.
- It MUST NOT repeat the first-cycle eight-second dwell once four indexes have completed.
- Before the next dwell, it MUST validate a fresh station notch, using the same validation as the P0 reference.
- It MUST then identify the pan at Station 1 as the pan that was at Station 1 when preheating was interrupted, advanced by the number of station notches the carousel stopped at during maintenance plus one. That validated resume notch counts as one completed index.

If an override interrupts preheating before P0 has been validated, joystick UP MUST start that preheat session from its beginning. When bypass is ON, the complete four-pan preheating sequence MUST be skipped; normal production station movement and its notch reference MUST still occur before the first production cycle.

#### Scenario: Temperature checks are disabled while preheat bypass is off
- **WHEN** the operator starts an order while per-cycle temperature checks are disabled and preheating bypass is OFF
- **THEN** the machine still runs the preheating sequence before beginning production cycles
- **AND** it skips only the per-cycle temperature validation controlled by that setting

#### Scenario: Eight-second dwell during the first preheat cycle
- **WHEN** preheating has established the P0 reference and the carousel is at any of its first four indexes
- **THEN** every station holds for eight active seconds while the pan at Station 1 is measured, regardless of burner routes or readings
- **AND** the carousel advances one notch afterward so each pan moves through each station in turn

#### Scenario: Five-second rotating station dwell
- **WHEN** the first four indexes have completed, no pan below 130°C is at Station 2 or Station 3, the pan at Station 1 has no valid reading of at least 130°C, and at least one pan has no valid reading or a latest reading of 100°C or below
- **THEN** every station holds for five active seconds at that index while the pan at Station 1 is measured
- **AND** the carousel advances one notch afterward so each pan moves through each station in turn

#### Scenario: Three-second dwell once all pans exceed 100°C
- **WHEN** the first four indexes have completed, no pan below 130°C is at Station 2 or Station 3, the pan at Station 1 has a latest reading below 130°C, and all four pans have valid latest Station 1 readings strictly above 100°C at the start of an index's dwell
- **THEN** every station holds for three active seconds at that index

#### Scenario: Dwell returns to five seconds when a pan drops to 100°C or below
- **WHEN** the three-second dwell has been in use and a pan's latest valid reading is 100°C or below at the start of a later index's dwell, and neither the burner-priority nor the pass-through rule applies
- **THEN** that index holds for five active seconds
- **AND** the three-second dwell resumes only after all four latest readings are again strictly above 100°C

#### Scenario: Burner-priority dwell for a pan below 130°C
- **WHEN** the first four indexes have completed and a pan whose latest valid reading is below 130°C is at Station 2/Burner 1 or Station 3/Burner 2 at the start of an index's dwell
- **THEN** every station holds for five active seconds at that index, even if all four pans read above 100°C
- **AND** the burner-priority dwell takes precedence over the pass-through dwell for the pan at Station 1

#### Scenario: Pass-through dwell for a pan already at target
- **WHEN** the first four indexes have completed, no pan below 130°C is at Station 2 or Station 3, and the pan arriving at Station 1 has a valid latest reading of at least 130°C
- **THEN** every station holds for one and a half active seconds while the pan at Station 1 takes a fresh reading
- **AND** the carousel then advances one notch

#### Scenario: Pan found below target during a pass-through dwell
- **WHEN** the pan at Station 1 ends a pass-through dwell with a reading below 130°C
- **THEN** that pan is routed to Station 2/Burner 1 and Station 3/Burner 2 as a cold pan
- **AND** the next index uses the five-second burner-priority dwell
- **AND** that reading does not satisfy completion

#### Scenario: Forced-air cooling within the active dwell
- **WHEN** the pan at Station 1 reads above 145°C during a one-and-a-half-, three-, five-, or eight-second dwell
- **THEN** forced-air cooling is active for that pan only within that dwell and is turned off before the carousel advances

#### Scenario: Preheating runs only for a new order
- **WHEN** the operator starts a new order with preheating bypass OFF
- **THEN** a new preheat session begins with no recorded pan readings and the first-cycle eight-second dwell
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
- **AND** each pan's recorded reading and burner route stay with that pan
- **AND** the eight-second first-cycle dwell is not repeated if four indexes had already completed

#### Scenario: Override before the P0 reference
- **WHEN** an override interrupts preheating before the P0 notch has been validated and the operator later presses joystick UP
- **THEN** preheating begins from its start with a fresh P0 notch search

#### Scenario: Any pan below target is routed to a burner
- **WHEN** one or more measured pans are below 130°C, regardless of how many other pans exceed 145°C
- **THEN** the current carousel index completes its full staged active dwell
- **AND** each measured cold pan is tracked separately and indexed through Station 2/Burner 1 and Station 3/Burner 2
- **AND** after the first cycle, every index at which that pan is at Station 2 or Station 3 uses the five-second burner-priority dwell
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
- **AND** after the alert it logs preheat completion, shows the preheating exit message, and then enters the production cycle

#### Scenario: Ready alert interrupted by pause or stop
- **WHEN** pause or stop is requested during the preheat completion alert
- **THEN** the buzzer is de-energized as part of the control response
- **AND** production does not begin until the alert completes and preheating resumes successfully

#### Scenario: Preheating bypass skips the full preheat sequence
- **WHEN** the operator starts an order with preheating bypass ON
- **THEN** the machine skips all four-pan preheating measurements, station dwells, burner routing, and the preheat ready alert
- **AND** it proceeds to normal production without assigning preheating pan identities or temperatures
- **AND** normal production station movement still establishes its station-notch reference before the first production cycle
