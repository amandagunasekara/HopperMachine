# Oil-Feed Control Specification

## Purpose

Defines how the operator sets and verifies the oil-feed relay ON-duration on the OLED, and ensures the production sequence uses the saved duration when dispensing oil.

## Requirements

### Requirement: OLED oil-feed duration controls the production relay pulse
The system MUST let the operator edit the oil-feed relay ON-duration from 100 ms through 10,000 ms in 100 ms increments. The OLED MUST display the selected duration as seconds with sufficient precision to show every 100 ms change, and the displayed value MUST update when the operator increases or decreases the setting. Selecting save MUST persist the value, and the production oil-feed relay MUST remain ON for the saved duration during the oil-feed phase. The value MUST be bounded to the supported range before it is displayed or used. Existing order sequencing and stop/pause handling MUST remain effective while the relay is active.

#### Scenario: Increase oil-feed duration from the OLED
- **WHEN** the operator increases the selected oil-feed duration in edit mode
- **THEN** the OLED shows the increased duration in seconds, including tenths of a second
- **AND** after saving, the next oil-feed phase keeps the oil-feed relay ON for the selected duration

#### Scenario: Decrease oil-feed duration from the OLED
- **WHEN** the operator decreases the selected oil-feed duration in edit mode
- **THEN** the OLED shows the decreased duration in seconds, including tenths of a second
- **AND** after saving, the next oil-feed phase keeps the oil-feed relay ON for the selected duration

#### Scenario: Oil-feed duration stays within its supported bounds
- **WHEN** the operator attempts to increase the setting above 10,000 ms or decrease it below 100 ms
- **THEN** the setting remains at the corresponding bound and the OLED continues to show that bounded value

#### Scenario: Saved oil-feed duration survives restart
- **WHEN** the operator saves an oil-feed duration and restarts the controller
- **THEN** the OLED shows the saved duration and the production oil-feed relay uses it for its ON-time

#### Scenario: Stop or pause interrupts oil feeding
- **WHEN** a stop or pause request occurs while the oil-feed relay is ON
- **THEN** the existing cooperative stop/pause behavior de-energizes the relay and does not leave it ON beyond the requested duration
