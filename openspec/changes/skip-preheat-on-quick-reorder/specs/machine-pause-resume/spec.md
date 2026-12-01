# Spec Delta

## MODIFIED Requirements

### Requirement: Preheating is independent of per-cycle temperature checks
When preheating bypass is OFF, the system MUST run a four-pan preheat sequence before entering the order's repeated production cycle, independently of the per-cycle temperature-check setting. Before assigning the P0 identity or recording its temperature on any preheat start, including the first order after machine startup, it MUST establish the Station 1 reference from a fresh station-notch transition. An already-active notch level MUST NOT by itself validate the carousel position. The operator MUST position physical pan P0 at Station 1 before starting. The carousel MUST stop at the detected notch edge and confirm that the sensor remains active for 50 ms while stationary before publishing P0 or measuring its temperature. If the notch is not validated within the bounded search, the machine MUST fault or otherwise remain out of preheating without identifying or measuring a pan. At each indexed carousel position it MUST dwell for a number of active seconds set by the coldest pan's latest valid Station 1 reading, then advance one notch. A pan with no valid reading yet MUST be treated as below 80°C. The dwell MUST be selected when that dwell begins, as follows:
- **Eight active seconds** while any pan is below 80°C.
- **Five active seconds** while every pan is at least 80°C and any pan is below 115°C.
- **Three active seconds** while every pan is at least 115°C.

The pan at Station 1 MUST be measured during its dwell, and the measured pan identity and temperature MUST be published. The pan's reading at the end of its Station 1 dwell MUST be the reading used for completion and routing. The machine MUST remain in preheating until all four pans have valid Station 1 readings of at least 130°C; unknown readings and readings below 130°C MUST NOT satisfy completion. When all four pans reach 130°C, preheating MUST end and the hopper-making sequence MUST begin. During a dwell, forced-air cooling MUST be on while the pan at Station 1 reads above 140°C, and MUST be switched off as soon as that pan reads 140°C or below or the dwell ends, whichever comes first. Cooling MUST NOT extend a dwell. Existing cooperative pause/stop behavior MUST remain active during notch seeking, debounce, dwell, and movement. Preheating MUST start only as part of starting a new order, and every new order MUST begin a new preheat session, except when the quick-reorder rule applies: when the per-cycle temperature check is ON and the order starts within 5 minutes of the end of the previous order's production (whether that order finished, was stopped, or faulted), the complete four-pan preheating sequence MUST be skipped, exactly as when bypass is ON. The skip MUST NOT apply when the temperature check is OFF, when no production has ended since the machine started, or when more than 5 minutes have passed. A production run ends when the order's repeated production cycle stops for any reason; an order stopped before its production cycle began does not end a production run. A maintenance or cleaning override MUST NOT start a new preheat session. If an override interrupts preheating after P0 has been validated, joystick UP MUST resume the same session in place:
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
- **WHEN** the operator starts a new order with preheating bypass OFF, and the quick-reorder rule does not apply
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

#### Scenario: Quick reorder skips preheating
- **WHEN** the per-cycle temperature check is ON, preheating bypass is OFF, and the operator starts a new order 3 minutes after the previous order's production ended
- **THEN** the machine skips the complete four-pan preheating sequence and logs that preheating was skipped for a quick reorder, with the time since the last production
- **AND** it shows the preheating exit message and begins normal production with its station-notch reference
- **AND** the per-cycle temperature check decides for each pan whether to pour, cool, or skip

#### Scenario: Reorder after the window preheats
- **WHEN** the operator starts a new order more than 5 minutes after the previous order's production ended
- **THEN** the machine runs the preheating sequence as for any new order

#### Scenario: Quick reorder with temperature check OFF preheats
- **WHEN** the per-cycle temperature check is OFF and the operator starts a new order within 5 minutes of the previous order's production ending
- **THEN** the machine runs the preheating sequence as for any new order

#### Scenario: Stopped order also starts the window
- **WHEN** the operator stops an order during production and starts a new order 2 minutes later with the temperature check ON
- **THEN** preheating is skipped

#### Scenario: First order after power-on preheats
- **WHEN** the operator starts the first order after the machine starts, or every earlier order was stopped before its production cycle began
- **THEN** the machine runs the preheating sequence

### Requirement: Display preheating mode and exit
While the machine is performing the preheating sequence, the OLED details screen MUST be titled "Pre-Heating Mode". After successful preheating, or when bypass or the quick-reorder rule skips preheating, the OLED MUST display "Exiting PRE-HEATING" for approximately one second before showing the production status. The transition MUST continue servicing pause and stop requests, and production MUST NOT begin while a pause, stop, or fault is pending.

#### Scenario: OLED identifies active preheating
- **WHEN** the machine is performing the four-pan preheating sequence
- **THEN** the OLED details screen displays the title "Pre-Heating Mode"

#### Scenario: OLED identifies preheating exit
- **WHEN** the ready alert has completed successfully, or bypass or the quick-reorder rule has skipped the preheating sequence
- **THEN** the OLED displays "Exiting PRE-HEATING" for approximately one second
- **AND** the machine continues to respond to pause and stop requests during the message
- **AND** production begins only after the message interval completes without a pending pause, stop, or fault
