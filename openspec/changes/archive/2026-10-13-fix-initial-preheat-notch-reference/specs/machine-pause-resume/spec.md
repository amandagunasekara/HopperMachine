# Spec Delta

## MODIFIED Requirements

### Requirement: Preheating is independent of per-cycle temperature checks
The system MUST run a four-pan preheat sequence before entering the order's repeated production cycle, independently of the per-cycle temperature-check setting. Before assigning the P0 identity or recording its temperature on any preheat start, including the first order after machine startup, it MUST establish the Station 1 reference from a fresh station-notch transition. An already-active notch level MUST NOT by itself validate the carousel position. The operator MUST position physical pan P0 at Station 1 before starting. The carousel MUST stop at the detected notch edge and confirm that the sensor remains active for 50 ms while stationary before publishing P0 or measuring its temperature. If the notch is not validated within the bounded search, the machine MUST fault or otherwise remain out of preheating without identifying or measuring a pan. It MUST dwell five active seconds at each indexed carousel position, then advance one notch. The pan at Station 1 MUST be measured during its dwell, and the measured pan identity and temperature MUST be published. The machine MUST remain in preheating until all four pans have valid Station 1 readings of at least 130°C; unknown readings and readings below 130°C MUST NOT satisfy completion. Existing cooperative pause/stop behavior MUST remain active during notch seeking, debounce, dwell, and movement. The same fresh-notch validation MUST remain in effect when preheating restarts after a maintenance override.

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
- **WHEN** preheating starts, including the first order after startup, and before any pan temperature is assigned
- **THEN** the carousel moves until the station sensor clears and then detects a new notch activation, even if the sensor was already active when preheating began
- **AND** carousel motion stops at the new notch edge and the sensor remains active for 50 ms while stationary
- **AND** only after this validation does the system label the pan at Station 1 as P0 and record its temperature
- **AND** a missing or unstable notch does not result in P0 assignment or a pan temperature measurement

#### Scenario: All pan targets are met
- **WHEN** all four pans have valid readings of at least 130°C at Station 1
- **THEN** the machine sounds a distinct three-beep ready alert
- **AND** after the alert it logs preheat completion and enters the production cycle

#### Scenario: Ready alert interrupted by pause or stop
- **WHEN** pause or stop is requested during the preheat completion alert
- **THEN** the buzzer is de-energized as part of the control response
- **AND** production does not begin until the alert completes and preheating resumes successfully
