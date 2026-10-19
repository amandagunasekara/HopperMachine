# Proposal

## Why

The configuration menu places all rows at fixed OLED coordinates even though the complete list does not fit cleanly with its status/footer text. This can make lower settings difficult to reach or read, and there is no explicit menu item to return to the main status screen without saving.

## What Changes

- Make the configuration menu display a scrollable viewport that follows joystick UP/DOWN selection and keeps the selected row visible.
- Add a `BACK` menu item that returns to the main status screen.
- Selecting `BACK` discards unsaved configuration edits; `[SET & SAVE]` remains the explicit action for persisting edits.
- Require the operator to press the joystick switch to enter edit mode for each setting, then press it again to exit edit mode; horizontal joystick movement adjusts a setting only while its edit mode is active.
- Keep `[SET & SAVE]` as the only action that persists configuration changes.

## Capabilities

### New Capabilities
- `oled-configuration-menu`: Scrollable OLED configuration navigation, explicit back navigation, and unsaved-edit handling.

### Modified Capabilities

## Impact

- `src/display_task.cpp`: configuration menu rendering, joystick row navigation, and back/save selection behavior.
- OLED menu interaction and parameter persistence behavior; no hardware, parameter schema, or dependency changes.
