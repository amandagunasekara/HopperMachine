# Tasks

## 1. Scrollable Menu Layout

- [x] 1.1 Define the complete configuration-menu entry order, including `[SET & SAVE]` and `BACK`, and a viewport calculation that keeps the selected entry visible; verify focused tests cover first/last selection, scrolling at both ends, and the number of visible rows.
- [x] 1.2 Render menu entries through the scrollable viewport and reserve OLED space for edit/unsaved indicators; verify every menu entry is readable and no entry overlaps the footer at 128×128 resolution.
- [x] 1.3 Require the joystick switch to enter and exit edit mode for each setting, allow LEFT/RIGHT changes only while editing, and prevent row navigation until edit mode is exited; verify horizontal movement outside edit mode makes no changes and every setting/action remains reachable.

## 2. Save and Back Actions

- [x] 2.1 Keep `[SET & SAVE]` as the only persistence action, requiring edit mode to be exited before it can be selected, and return to status after saving; verify switch exit alone does not persist changes and saved values remain persisted through restart.
- [x] 2.2 Implement `BACK` to restore the last saved parameter snapshot, clear the unsaved indicator, and return to the status screen without writing unsaved edits; verify the saved settings remain unchanged after BACK.

## 3. Verification

- [x] 3.1 Run focused menu-navigation tests and build the ESP32-S3 firmware; verify both pass.
- [ ] 3.2 On hardware, scroll from the first setting through `[SET & SAVE]` and `BACK`, adjust a value, test save and discard separately, and verify all selected rows stay visible without footer overlap.
