# Spec Delta

## Purpose

Keeps production forced-air cooldown at Station 1 inside the cycle window, so an overheated pan never delays the carousel and the hoppers on the burners are not overcooked.

## ADDED Requirements

### Requirement: Temperature limits are single configurable values
The production temperature check and cooldown SHALL use one configured maximum pan temperature and one configured minimum pan temperature. Every decision, log line and the cooldown target SHALL follow those values, so changing either value changes all related behavior without other edits. The scenarios below use a maximum of 145 °C and a minimum of 130 °C as examples only.

#### Scenario: Maximum is changed
- **WHEN** the configured maximum pan temperature is changed from 145 °C to 150 °C and a pan reads 148 °C
- **THEN** no cooldown runs, the pour proceeds, and the log shows 150 °C as the maximum

### Requirement: Cycle window runs from notch detection
A production cycle window SHALL start when the station sensor detects the notch that stops the carousel, and SHALL last the configured cycle time of active (unpaused) time. The second nozzle pass (CCW) SHALL finish within the window. If the pour finishes early, the lid SHALL stay closed until the window ends, so every cycle has the same length.

#### Scenario: Normal pan waits out the cycle
- **WHEN** the cycle time is 25 s and the second nozzle pass of a pan that needed no cooldown finishes 19 s after the notch was detected
- **THEN** the lid stays closed for the remaining 6 s and opens 25 s after the notch

#### Scenario: Hot pan finishes the pour within the cycle
- **WHEN** the cycle time is 25 s and a pan above the maximum arrives
- **THEN** the cooldown budget leaves enough time for the relay sequence and both nozzle passes to finish within 25 s of the notch

### Requirement: Production cooldown is limited to the cycle window budget
When the temperature check is enabled and a valid pan reading is above the maximum pan temperature, the firmware SHALL run forced-air cooldown for no longer than the cooldown budget. The cooldown budget SHALL be the cycle time, minus the active time already used in the current cycle window when cooldown starts, minus a fixed pour reserve that covers the relay sequence and both pour passes (CW and CCW). The pour reserve SHALL be 15 seconds. If this result is zero or negative, the budget SHALL be zero. Changing the cycle time SHALL change the budget accordingly.

#### Scenario: Very hot pan uses the remaining budget
- **WHEN** the cycle time is 25 s, settling, lid close and the temperature check used 5 s of the window, and a valid reading is 200 °C with a maximum of 145 °C
- **THEN** the air relay switches ON for at most 5 s (25 − 5 − 15)

#### Scenario: Cycle time too short for any cooldown
- **WHEN** a valid reading is above the maximum and the cycle time minus the elapsed window time is 15 s or less
- **THEN** the air relay is not switched on for cooldown and the firmware proceeds directly to the pour

### Requirement: Cooldown ends at target or budget, whichever comes first
During production cooldown the firmware SHALL switch the air relay OFF and continue to the pour as soon as either a valid reading is at or below the maximum pan temperature, or the cooldown budget is used up. When the budget is used up first, the firmware SHALL pour at the current pan temperature, even if it is still above the maximum.

#### Scenario: Pan reaches target within budget
- **WHEN** a pan at 160 °C cools to the 145 °C maximum after 4 s of a 7 s budget
- **THEN** the air relay switches OFF at that reading, the pour runs, and the remaining time is spent in the cycle dwell

#### Scenario: Budget runs out before target
- **WHEN** a pan is still above the maximum when the cooldown budget is used up
- **THEN** the air relay switches OFF, the firmware logs that the budget ran out together with the current pan temperature, and the pour runs

#### Scenario: Cycle time is not exceeded by cooldown
- **WHEN** a pan arrives above the maximum and the relay sequence and both pour passes take no longer than the pour reserve
- **THEN** the cycle window ends at the configured cycle time, not later

### Requirement: Paused time does not use up the cooldown budget
The cooldown budget SHALL count only active (unpaused) time, the same way the cycle window does. Time the machine spends paused during the temperature check or cooldown SHALL NOT reduce the budget.

#### Scenario: Pause during cooldown
- **WHEN** the machine is paused for 30 s after 2 s of a 7 s cooldown budget and is then resumed
- **THEN** cooldown may continue for up to 5 more seconds of active time

### Requirement: Existing cooldown exits are preserved
Bounding cooldown by the budget SHALL NOT change the other temperature-check outcomes. A pan whose valid reading is below the minimum pan temperature after all attempts SHALL still skip the pour and wait out the cycle window. If the sensor becomes invalid during cooldown, the firmware SHALL still switch the air relay OFF, skip the pour for that pass and continue the cycle. A stop request during cooldown SHALL still switch the air relay OFF and end the cycle.

#### Scenario: Cold pan unchanged
- **WHEN** every temperature-check attempt reads below the minimum pan temperature
- **THEN** no cooldown runs, the pour is skipped, and the carousel advances after the cycle time

#### Scenario: Sensor lost before budget runs out
- **WHEN** the sensor becomes invalid during cooldown while budget remains
- **THEN** the air relay switches OFF and the pour is skipped for that pass

### Requirement: Cooldown outcome is logged
At cooldown start the firmware SHALL log the starting pan temperature, the maximum pan temperature and the cooldown budget. At cooldown end it SHALL log the outcome (target reached, budget used up, budget zero, sensor lost or aborted), the pan temperature and the active cooldown time.

#### Scenario: Budget-exhausted log
- **WHEN** cooldown ends because the budget is used up
- **THEN** the serial log contains a single line that identifies the budget outcome and shows the pan temperature at pour and the cooldown time used
