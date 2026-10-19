# Spec Delta

## MODIFIED Requirements

### Requirement: Preheating is independent of per-cycle temperature checks
When preheating bypass is OFF, the system MUST run a four-pan preheat sequence before entering the order's repeated production cycle, independently of the per-cycle temperature-check setting. Before assigning the P0 identity or recording its temperature on any preheat start, including the first order after machine startup, it MUST establish the Station 1 reference from a fresh station-notch transition. An already-active notch level MUST NOT by itself validate the carousel position. The operator MUST position physical pan P0 at Station 1 before starting. The carousel MUST stop at the detected notch edge and confirm that the sensor remains active for 50 ms while stationary before publishing P0 or measuring its temperature. If the notch is not validated within the bounded search, the machine MUST fault or otherwise remain out of preheating without identifying or measuring a pan. It MUST dwell five active seconds at each indexed carousel position, then advance one notch. The pan at Station 1 MUST be measured during its dwell, and the measured pan identity and temperature MUST be published. The machine MUST remain in preheating until all four pans have valid Station 1 readings of at least 130°C; unknown readings and readings below 130°C MUST NOT satisfy completion. Existing cooperative pause/stop behavior MUST remain active during notch seeking, debounce, dwell, and movement. The same fresh-notch validation MUST remain in effect when preheating restarts after a maintenance override. When bypass is ON, the complete four-pan preheating sequence is skipped; the normal production station movement and its notch reference MUST still occur before the first production cycle.

#### Scenario: Temperature checks are disabled
- **WHEN** the operator starts an order while per-cycle temperature checks are disabled and preheating bypass is OFF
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
- **AND** after the alert it logs preheat completion, shows the preheating exit message, and then enters the production cycle

#### Scenario: Ready alert interrupted by pause or stop
- **WHEN** pause or stop is requested during the preheat completion alert
- **THEN** the buzzer is de-energized as part of the control response
- **AND** production does not begin until the alert completes and preheating resumes successfully

#### Scenario: Preheating bypass skips the full preheat sequence
- **WHEN** the operator starts an order with preheating bypass ON
- **THEN** the machine skips all four-pan preheating measurements, station dwells, burner routing, and the preheat ready alert
- **AND** it proceeds to normal production without assigning preheating pan identities or temperatures
- **AND** the normal production station movement still establishes its station-notch reference before the first production cycle

## ADDED Requirements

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
