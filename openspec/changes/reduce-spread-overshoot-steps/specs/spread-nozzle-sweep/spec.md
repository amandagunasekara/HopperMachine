# Spec Delta

## Purpose

Defines how the batter-spreading nozzle performs its production pour pass and return pass, including where it comes to rest after each spread-sensor trigger.

## ADDED Requirements

### Requirement: Spread nozzle stops a fixed distance past the sensor on each pass
Each production pour MUST run one clockwise (CW) pour pass followed by one counter-clockwise (CCW) return pass. Each pass MUST accept exactly one spread-sensor trigger, after the existing startup mask and sensor lockout. After the CW pour pass detects the sensor, the nozzle MUST come to rest 20 steps further CW from the detected position. After the CCW return pass detects the sensor, the nozzle MUST come to rest 100 steps further CCW from the detected position, and that rest position MUST be treated as the nozzle's initial position for the next pour. The nozzle MUST use its normal configured speed and deceleration. It MAY coast past the commanded rest position while decelerating, but it MUST settle at that position before the pass is reported complete. Pause and stop requests MUST remain serviced during the extra travel. A return pass interrupted before the nozzle settles MUST NOT establish the initial-position reference.

#### Scenario: CW pour pass stops 20 steps past the sensor
- **WHEN** the CW pour pass detects the spread sensor at position S
- **THEN** the nozzle comes to rest at S + 20 steps in the CW direction
- **AND** the pour pass is reported complete only after it has settled there

#### Scenario: CCW return pass stops 100 steps past the sensor
- **WHEN** the CCW return pass detects the spread sensor at position S
- **THEN** the nozzle comes to rest at S − 100 steps, 100 steps further in the CCW direction
- **AND** that position is established as the nozzle's initial position for the next pour

#### Scenario: Return pass interrupted during the extra travel
- **WHEN** pause or stop is requested after the CCW sensor trigger but before the nozzle settles
- **THEN** the nozzle stops under control
- **AND** the initial-position reference is not established
