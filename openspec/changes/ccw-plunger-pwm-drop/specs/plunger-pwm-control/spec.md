# Spec Delta

## Purpose

Defines how fast the batter plunger runs during the production pour (CW) and return (CCW) passes, and how the operator sets the return-pass speed from the OLED configuration menu.

## ADDED Requirements

### Requirement: Plunger runs at a reduced PWM during the CCW return pass
During each production pour, the plunger MUST run at the configured PLUNGER_PWM during the CW pour pass. During the CCW return pass, it MUST run at PLUNGER_PWM minus the configured CCW PWM DROP. If the drop is equal to or greater than PLUNGER_PWM, the result MUST be 0 and the plunger MUST stay off for the whole return pass. The plunger MUST be off between the two passes, MUST be switched off once the return pass has settled at the nozzle's initial position, and MUST follow existing pause, stop, and emergency-stop output handling during the return pass. The values in effect when the pour starts MUST be used for both passes.

#### Scenario: Return pass runs at CW PWM minus the drop
- **WHEN** PLUNGER_PWM is 150 and CCW PWM DROP is 40
- **THEN** the plunger runs at 150 during the CW pour pass and at 110 during the CCW return pass

#### Scenario: Drop equal to CW PWM keeps the current flow
- **WHEN** PLUNGER_PWM is 150 and CCW PWM DROP is 150
- **THEN** the plunger runs at 150 during the CW pour pass and stays off (0) during the CCW return pass

#### Scenario: Drop larger than CW PWM never goes negative
- **WHEN** PLUNGER_PWM is 100 and CCW PWM DROP is 120
- **THEN** the plunger stays off (0) during the CCW return pass

#### Scenario: Plunger stops after the return pass
- **WHEN** the CCW return pass settles at the nozzle's initial position
- **THEN** the plunger output is set to 0 before the pour result is evaluated

#### Scenario: Pause during the return pass
- **WHEN** pause is requested while the plunger is running during the CCW return pass
- **THEN** the plunger output is switched off with the other outputs
- **AND** on resume of the interrupted pass, it returns to the same CCW PWM

### Requirement: Configure the CCW PWM drop from the OLED menu
The configuration menu MUST provide a CCW PWM DROP setting, adjustable from 0 to 255 in steps of 1. It MUST use the existing edit interaction: a joystick-switch press enters edit mode, LEFT and RIGHT change the value only while editing, another press exits edit mode, and only SET & SAVE persists a change. The value MUST default to 40 for factory settings, and also for any saved configuration that lacks a valid CCW PWM DROP value. That migrated default MUST be persisted without changing other saved settings. The OLED MUST show the current value on its row.

#### Scenario: Operator saves a new drop
- **WHEN** the operator edits CCW PWM DROP to 60 and selects SET & SAVE
- **THEN** the value 60 is persisted and used by the next pour's CCW return pass

#### Scenario: Unsaved change is discarded
- **WHEN** the operator changes CCW PWM DROP and leaves with BACK instead of SET & SAVE
- **THEN** the saved value is unchanged

#### Scenario: Existing machine upgrades
- **WHEN** firmware loads a saved configuration created before this setting existed, or with an invalid stored value
- **THEN** CCW PWM DROP becomes 40 and is persisted
- **AND** every other saved setting keeps its value

#### Scenario: Value limits
- **WHEN** the operator presses LEFT at 0 or RIGHT at 255 while editing
- **THEN** the value stays at 0 or 255 respectively
