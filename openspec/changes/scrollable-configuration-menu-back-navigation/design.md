# Design

## Context

See `proposal.md` for motivation and `specs/oled-configuration-menu/spec.md` for the user-visible behavior. The OLED is 128×128 pixels and the current menu draws each setting at a fixed y-coordinate. The joystick already navigates rows by moving `menuIndex`; the current list has eight setting entries plus `[SET & SAVE]`, and rendering overlaps or crowds the lower display area. Menu values are edited in RAM and are persisted by the existing save flow.

## Goals / Non-Goals

**Goals:**
- Keep one menu selection model while rendering only the rows that fit in the usable viewport.
- Keep the current selected row visible as UP/DOWN navigation changes the selection.
- Provide distinct `[SET & SAVE]` and `BACK` entries, with BACK restoring the last saved parameter snapshot.
- Require explicit switch entry and exit for each setting's edit mode, and reserve persistence for `[SET & SAVE]`.

**Non-Goals:**
- Change individual parameter ranges, adjustment behavior, or EEPROM layout.
- Change navigation or controls on the main status screen.
- Add scrolling animations or new hardware.

## Decisions

1. **Use a selection index and a derived viewport start.** Keep joystick navigation based on a menu-entry index and calculate the first visible row from the selected index and the number of rows that fit. This avoids maintaining a second mutable scroll position that could become inconsistent with selection. Preserve cyclic UP/DOWN navigation across settings, save, and back.

2. **Reserve footer space and render a compact row list.** Render menu entries at consistent row intervals within the area above the footer, replacing fixed positions for every setting. Keep edit/unsaved status in reserved display space or compact indicators so it cannot overwrite the visible menu rows.

3. **Treat BACK as discard, not implicit save.** `[SET & SAVE]` remains the only commit action. On BACK, restore the parameter snapshot updated by the existing save flow, clear the unsaved indication, and return to status. This avoids persisting changes the operator explicitly chose not to save and keeps the decision visible in the menu interaction.

4. **Gate setting adjustment with explicit edit mode.** The switch enters and exits edit mode on a selected setting. Process horizontal changes only while editing; vertical selection moves only when not editing, so the operator must exit edit mode with the switch before navigating to another row. Exiting edit mode does not save. `[SET & SAVE]` and `BACK` remain switch-activated actions when selected outside edit mode, and horizontal movement never activates them.

## Risks / Trade-offs

- [A compact row layout may make values less legible] → Use the existing text size and reserve space for the selection marker; confirm the final visible-row count against the 128×128 display.
- [BACK could unexpectedly discard work] → Keep `[SET & SAVE]` explicit and show the existing unsaved indicator while editing; validate that BACK restores saved values and clears that indicator.
- [Adding menu entries shifts numeric indices] → Use named entry-count/index constants or equivalent centralized mapping so drawing and input handling stay aligned.
- [Editing state could accidentally commit or lose values] → Keep switch exit separate from persistence, save only through `[SET & SAVE]`, and restore the last saved snapshot only on BACK.

## Migration Plan

No persistent-data migration is needed. Replace menu row coordinate/index assumptions, retain existing persisted parameter values and save code, and verify menu scrolling, all row actions, save, and discard-on-back behavior. Rollback can restore the prior display and input handling without changing EEPROM contents.
