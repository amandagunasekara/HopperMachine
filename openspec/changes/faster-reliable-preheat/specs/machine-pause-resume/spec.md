# Spec Delta

## REMOVED Requirements

### Requirement: Preheating is independent of per-cycle temperature checks
**Reason**: Replaced by "Preheating runs before production with measured, adaptive holds". The fixed 8/5/3 s holds chosen by the coldest pan, and completion at 130 °C, are replaced by a survey lap, custom holds and completion at the production pour minimum. Every other rule of this requirement is carried over unchanged into the new requirement.
**Migration**: No operator action. The fixed holds remain available as a compile-time fallback mode (see design.md).

## ADDED Requirements

### Requirement: Preheating runs before production with measured, adaptive holds
When preheating bypass is OFF, the system MUST run a four-pan preheat sequence before entering the order's repeated production cycle, independently of the per-cycle temperature-check setting. Its goal is to reach production temperature on every pan in the least active time while finishing only on measured readings.

**Station reference.** Before assigning the P0 identity or recording its temperature on any preheat start, including the first order after machine startup, the system MUST establish the Station 1 reference from a fresh station-notch transition. An already-active notch level MUST NOT by itself validate the carousel position. The operator MUST position physical pan P0 at Station 1 before starting. The carousel MUST stop at the detected notch edge and confirm that the sensor remains active for 50 ms while stationary before publishing P0 or measuring its temperature. If the notch is not validated within the bounded search, the machine MUST fault or otherwise remain out of preheating without identifying or measuring a pan.

**Stations.** Station 1 measures and has no burner. Station 2 (Burner 1), Station 3 (Burner 2) and Station 4 (Burner 3) are burner stations. At each indexed position, the system MUST hold for the selected number of active seconds, then advance one notch.

**Survey lap.** While any pan has no valid Station 1 reading, every hold MUST be the measure hold: one active second, extended only as described under "Settled readings".

**Adaptive holds.** Once all four pans have a reading, the system MUST select each hold when it begins:
- The hold MUST be the measure hold unless extra time lets every pan below the completion temperature be predicted to read at least the completion temperature plus 2°C at its next Station 1 measurement within the current lap. In that case the hold MUST be extended by the needed time, up to 8 active seconds in total.
- If a pan below the completion temperature is at Station 1 when the hold begins, or the needed extra time cannot fit in the holds before that pan's next measurement, the hold MUST be the measure hold.
- Each prediction MUST use the pan's latest settled reading and its learned heating rate.
- A pan's heating rate MUST be learned from its two latest settled readings and the active time between them. Until a pan has two readings, or when a learned rate is not positive, a default rate of 0.6°C per active second MUST be used.
- Predictions MUST NOT be used to decide completion.

**Settled readings.** The pan at Station 1 MUST be measured during its hold, and the measured pan identity and temperature MUST be published. Only a valid reading taken after the carousel has been stopped for at least 0.5 active seconds MUST count as that pan's Station 1 reading. If no such reading has been taken when the selected hold ends, the hold MUST continue until one is taken, up to 3 active seconds in total for a measure hold. After that the pan MUST keep its previous reading state and be measured again on its next lap. The pan's last settled reading at the end of its hold MUST be the reading used for completion and routing.

**Completion.** The completion temperature MUST be 5°C below the configured minimum production pour temperature (the value the per-cycle temperature check uses to decide whether a pan is too cold to pour), so it follows that minimum when it is changed. The machine MUST remain in preheating until all four pans have valid settled Station 1 readings of at least the completion temperature. Unknown readings and readings below it MUST NOT satisfy completion. When all four pans reach it, the machine MUST log the total active preheat time, the number of holds, the hold mode, and each pan's final reading and learned rate. Preheating MUST then end and the hopper-making sequence MUST begin.

**Cooling and control.** During a hold, forced-air cooling MUST be on while the pan at Station 1 reads above 140°C, and MUST be switched off as soon as that pan reads 140°C or below or the hold ends, whichever comes first. Cooling MUST NOT extend a hold. Existing cooperative pause/stop behavior MUST remain active during notch seeking, debounce, holds and movement. Paused time MUST NOT count toward holds, heating-rate learning or the logged preheat time.

**Sessions and resume.** Preheating MUST start only as part of starting a new order, and every new order MUST begin a new preheat session. A maintenance or cleaning override MUST NOT start a new preheat session. If an override interrupts preheating after P0 has been validated, joystick UP MUST resume the same session in place:
- It MUST retain each pan's recorded readings, learned rates, burner route, and the completed index count.
- Before the next hold, it MUST validate a fresh station notch, using the same validation as the P0 reference.
- It MUST then identify the pan at Station 1 as the pan that was at Station 1 when preheating was interrupted, advanced by the number of station notches the carousel stopped at during maintenance plus one. That validated resume notch counts as one completed index.

If an override interrupts preheating before P0 has been validated, joystick UP MUST start that preheat session from its beginning. When bypass is ON, the complete four-pan preheating sequence MUST be skipped; normal production station movement and its notch reference MUST still occur before the first production cycle.

#### Scenario: Temperature checks are disabled while preheat bypass is off
- **WHEN** the operator starts an order while per-cycle temperature checks are disabled and preheating bypass is OFF
- **THEN** the machine still runs the preheating sequence before beginning production cycles
- **AND** it skips only the per-cycle temperature validation controlled by that setting

#### Scenario: Survey lap measures every pan with short holds
- **WHEN** a new preheat session has just established P0 and no other pan has been measured
- **THEN** each of the next stops holds for the one-second measure hold, extended only to take a settled reading
- **AND** after four stops every pan has a Station 1 reading, unless a reading was unavailable

#### Scenario: Warm pans finish after the survey lap
- **WHEN** a new preheat session starts and all four pans already read at least the completion temperature at Station 1
- **THEN** preheating completes after the survey lap without any longer hold

#### Scenario: Measure hold while cold pans need more than a lap
- **WHEN** all pans are measured and the coldest pan is predicted to be below the completion temperature at its next measurement even with eight-second holds
- **THEN** the hold is the one-second measure hold
- **AND** the carousel keeps indexing so the pans keep heating and are measured as often as possible

#### Scenario: Hold extended so the last cold pan finishes this lap
- **WHEN** one pan is below the completion temperature, is at a burner station, and is predicted to reach the completion temperature plus 2°C at its next measurement if this hold lasts 3 seconds instead of 1
- **THEN** this hold lasts about 3 seconds
- **AND** preheating completes when that pan's settled reading at Station 1 confirms the completion temperature

#### Scenario: No extra hold for a pan at Station 1
- **WHEN** the only pan below the completion temperature is at Station 1 when a hold begins
- **THEN** the hold is the measure hold, because Station 1 has no burner

#### Scenario: Prediction never completes preheating
- **WHEN** a pan is predicted to have reached the completion temperature but its settled Station 1 reading is below it
- **THEN** preheating continues and that pan is measured again on its next lap

#### Scenario: Heating rate is learned per pan
- **WHEN** a pan reads 100°C and, 30 active seconds later, 118°C at Station 1
- **THEN** its learned heating rate is 0.6°C per active second and is used for its next prediction
- **AND** a pan with only one reading uses the default rate of 0.6°C per active second

#### Scenario: Station 1 reading waits for the carousel to settle
- **WHEN** the carousel stops at a notch and the first valid sensor sample arrives 0.25 s later
- **THEN** that sample is not used as the pan's Station 1 reading
- **AND** a valid sample taken at least 0.5 s after the stop is used

#### Scenario: Measure hold extends for a missing reading
- **WHEN** a one-second measure hold ends without a valid settled reading of the pan at Station 1
- **THEN** the hold continues until a valid settled reading is taken, for no more than 3 active seconds in total
- **AND** if none is taken by then, the pan keeps its previous reading state, the carousel advances, and the pan is measured again on its next lap

#### Scenario: Forced-air cooling within the active hold
- **WHEN** the pan at Station 1 reads above 140°C during a hold
- **THEN** forced-air cooling switches on
- **AND** it switches off when that pan reads 140°C or below, or when the hold ends if the pan is still above 140°C
- **AND** the hold is not extended to finish cooling

#### Scenario: Preheating runs only for a new order
- **WHEN** the operator starts a new order with preheating bypass OFF
- **THEN** a new preheat session begins with no recorded pan readings or learned rates, so it starts with the survey lap
- **AND** exiting maintenance or cleaning never starts a new preheat session

#### Scenario: Preheating resumes in place after cleaning
- **WHEN** cleaning interrupts preheating after P0 was validated, the operator exits cleaning, and then presses joystick UP
- **THEN** the machine validates a fresh station notch and continues the same preheat session
- **AND** the pan at Station 1 is identified as the pan that was at Station 1 when preheating paused, plus one
- **AND** recorded readings, learned rates, burner routes, and the completed index count are retained

#### Scenario: Preheating resumes in place after maintenance rotated the carousel
- **WHEN** maintenance interrupts preheating after P0 was validated, the carousel stops at N station notches during maintenance, the operator exits maintenance, and then presses joystick UP
- **THEN** the machine validates a fresh station notch without reverse travel
- **AND** the pan at Station 1 is identified as the interrupted Station 1 pan advanced by N + 1 positions, modulo four
- **AND** each pan's recorded reading, learned rate, and burner route stay with that pan

#### Scenario: Override before the P0 reference
- **WHEN** an override interrupts preheating before the P0 notch has been validated and the operator later presses joystick UP
- **THEN** preheating begins from its start with a fresh P0 notch search

#### Scenario: Any pan below target is routed to a burner
- **WHEN** one or more measured pans are below the completion temperature, regardless of how many other pans exceed 140°C
- **THEN** the current carousel index completes its hold
- **AND** each measured cold pan is tracked separately and indexed through Station 2/Burner 1 and Station 3/Burner 2
- **AND** its route is cleared only after it returns to Station 1 and a fresh settled reading is at least the completion temperature
- **AND** the machine keeps the cold pan out of the production queue

#### Scenario: Pan identity is established at the Station 1 notch
- **WHEN** preheating starts, including the first order after startup, and before any pan temperature is assigned
- **THEN** the carousel moves until the station sensor clears and then detects a new notch activation, even if the sensor was already active when preheating began
- **AND** carousel motion stops at the new notch edge and the sensor remains active for 50 ms while stationary
- **AND** only after this validation does the system label the pan at Station 1 as P0 and record its temperature
- **AND** a missing or unstable notch does not result in P0 assignment or a pan temperature measurement

#### Scenario: Preheat finishes 5°C below the production minimum
- **WHEN** the configured minimum production pour temperature is 135°C and three pans read at least 130°C at Station 1 but one pan reads 128°C
- **THEN** preheating continues until that pan reads at least 130°C at Station 1
- **AND** a pan reading 132°C counts as complete

#### Scenario: Completion follows the production minimum
- **WHEN** the configured minimum production pour temperature is changed to 140°C
- **THEN** the completion temperature becomes 135°C without any other change

#### Scenario: All pan targets are met
- **WHEN** all four pans have valid settled Station 1 readings of at least the completion temperature
- **THEN** the machine logs the total active preheat time, the number of holds, the hold mode, and each pan's final reading and learned rate
- **AND** it sounds a distinct three-beep ready alert
- **AND** after the alert it logs preheat completion, shows the preheating exit message, and then enters the hopper-making sequence

#### Scenario: Ready alert interrupted by pause or stop
- **WHEN** pause or stop is requested during the preheat completion alert
- **THEN** the buzzer is de-energized as part of the control response
- **AND** production does not begin until the alert completes and preheating resumes successfully

#### Scenario: Preheating bypass skips the full preheat sequence
- **WHEN** the operator starts an order with preheating bypass ON
- **THEN** the machine skips all four-pan preheating measurements, station holds, burner routing, and the preheat ready alert
- **AND** it proceeds to normal production without assigning preheating pan identities or temperatures
- **AND** normal production station movement still establishes its station-notch reference before the first production cycle

### Requirement: Display elapsed preheat time
While the OLED shows the preheating screen, it MUST show the active time elapsed in the current preheat session as minutes and seconds (`PREHEAT TIME: m:ss`), on the row directly below the pan currently being checked. The time MUST start when the preheat session starts, before the Station 1 notch search, and MUST NOT include time spent paused. When a session resumes after an override, the time MUST continue from the session's original start. The preheating screen MUST show the configured completion temperature as its minimum target.

#### Scenario: Operator watches preheat time
- **WHEN** a preheat session has run for 1 minute 23 active seconds
- **THEN** the preheating screen shows `PREHEAT TIME: 1:23` below the checking-pan row

#### Scenario: Pause does not add to preheat time
- **WHEN** preheating is paused for 30 seconds and then resumed
- **THEN** the preheat time shown after resuming continues from the value it had when paused

#### Scenario: Minimum target follows the completion temperature
- **WHEN** the configured minimum production pour temperature is 135°C
- **THEN** the preheating screen shows `MIN TARGET: 130C`
