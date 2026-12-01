# Spec Delta

## Purpose

Defines how the firmware drives the machine's audible alarm: which ESP32-S3 GPIO it uses, the electrical level that sounds it, and how it behaves through boot, alerts, and pause or stop.

## ADDED Requirements

### Requirement: Buzzer is driven active-HIGH on GPIO45
The firmware SHALL drive the audible alarm from GPIO45, matching the U5 schematic net `Buzzer`. A HIGH level on GPIO45 SHALL sound the buzzer and a LOW level SHALL silence it. The firmware SHALL NOT drive GPIO0 for any buzzer function, leaving it free for the `IO_ESP_PROG` programming net.

#### Scenario: Alert sounds through GPIO45
- **WHEN** the firmware sounds any alert
- **THEN** GPIO45 is driven HIGH for each beep and LOW between beeps and after the alert
- **AND** GPIO0 is not toggled

#### Scenario: Idle machine is silent
- **WHEN** the machine is idle with no alert in progress
- **THEN** GPIO45 is held LOW and the buzzer is silent

### Requirement: Buzzer stays silent through boot
The buzzer SHALL NOT sound at any point from power-on or reset through the end of firmware initialization.

#### Scenario: Power-on
- **WHEN** the board powers on or resets
- **THEN** the buzzer is silent during reset, during the startup delay, and while peripherals are initialized
- **AND** the board boots normally from flash, with the buzzer driver not pulling GPIO45 HIGH at reset

### Requirement: Alert patterns are unchanged
Moving the buzzer pin and polarity SHALL NOT change any alert's timing or beep count.

#### Scenario: Preheat ready alert
- **WHEN** all pans meet the preheat target
- **THEN** the buzzer sounds three 150 ms beeps separated by 120 ms gaps

#### Scenario: Order complete alert
- **WHEN** the last hopper of an order reaches the removal station
- **THEN** the buzzer sounds three 400 ms beeps separated by 200 ms gaps

### Requirement: Pause and stop silence the buzzer and restore it on resume
When pause or stop is requested, the buzzer SHALL be silenced as part of the control response. When a paused operation resumes, the buzzer SHALL return to the state it had when the pause began.

#### Scenario: Pause during a beep
- **WHEN** pause is requested while the buzzer is sounding
- **THEN** the buzzer is silenced immediately
- **AND** on resume the buzzer is sounding again, as it was when the pause began

#### Scenario: Pause while silent
- **WHEN** pause is requested while the buzzer is silent
- **THEN** the buzzer stays silent through the pause and after resume

#### Scenario: Stop during an alert
- **WHEN** stop is requested during an alert
- **THEN** the buzzer is silenced and the alert does not continue
