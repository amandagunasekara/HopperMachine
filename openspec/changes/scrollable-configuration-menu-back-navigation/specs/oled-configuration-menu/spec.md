# Spec Delta

## Purpose

Defines how operators navigate the OLED configuration menu, reach every setting on the limited display, save changes, and return to the main status screen.

## ADDED Requirements

### Requirement: Configuration menu scrolls and provides explicit back navigation
The system MUST let the operator navigate configuration-menu entries using joystick UP and DOWN, keeping the selected entry visible as the menu scrolls on the OLED. Every setting, the `[SET & SAVE]` action, and a `BACK` action MUST be reachable. For each setting, the operator MUST press the joystick switch to enter edit mode before any change can be made, and MUST press the switch again to exit edit mode. Joystick LEFT and RIGHT MUST adjust the selected setting only while edit mode is active; horizontal movement outside edit mode MUST NOT change any setting. Exiting edit mode MUST NOT save changes. Selecting `[SET & SAVE]` MUST persist all current edits and return to the main status screen. Selecting `BACK` MUST return to the main status screen without saving and MUST discard edits made since the last save.

#### Scenario: Scroll through all configuration entries
- **WHEN** the operator navigates down or up through the configuration menu
- **THEN** the selected entry remains visible on the OLED as the list scrolls
- **AND** every setting, `[SET & SAVE]`, and `BACK` can be selected

#### Scenario: Adjust a setting while navigating
- **WHEN** the operator selects a setting and presses the joystick switch to enter edit mode
- **THEN** LEFT and RIGHT change only that selected setting according to its existing adjustment behavior
- **AND** pressing the switch again exits edit mode without saving the change

#### Scenario: Horizontal movement outside edit mode does not change settings
- **WHEN** the operator has selected a setting but has not entered edit mode, or has exited edit mode
- **AND** the operator moves the joystick LEFT or RIGHT
- **THEN** the selected setting remains unchanged

#### Scenario: Save configuration and return to status
- **WHEN** the operator selects `[SET & SAVE]` after exiting any setting's edit mode
- **THEN** the current configuration edits are persisted
- **AND** the main status screen is displayed

#### Scenario: Back out and discard unsaved edits
- **WHEN** the operator selects `BACK` after changing one or more settings without saving
- **THEN** the main status screen is displayed
- **AND** the unsaved edits are discarded and the last saved configuration remains in effect
