# Tasks

## 1. Oil-Feed Duration Model

- [x] 1.1 Add shared bounds and tested helpers for clamping the duration to 100–10,000 ms, stepping it in 100 ms increments, and formatting/displaying tenths of a second; verify unit tests cover lower/upper bounds and representative values including 0.1 s, 0.5 s, and 10.0 s.
- [x] 1.2 Clarify the existing persisted parameter's unit and meaning as oil relay ON-duration without changing the EEPROM structure layout; clamp invalid loaded values before use and display, and verify default and legacy EEPROM values remain readable.

## 2. OLED Settings and Persistence

- [x] 2.1 Update OLED increase/decrease handling to use the shared 100–10,000 ms bounds and 100 ms step; verify joystick edits cannot cross either bound.
- [x] 2.2 Rename the menu row to oil-feed time and display the value in seconds to tenths; verify the displayed value changes for both increase and decrease actions and fits the OLED row at 10.0 seconds.
- [x] 2.3 Preserve the existing save interaction and persist the selected duration; verify after reboot the OLED shows the saved duration and the unsaved indicator behaves as before.

## 3. Production Relay Integration

- [x] 3.1 Load the saved oil-feed duration into the machine parameter cache and use it instead of the hard-coded 300 ms feed relay pulse; verify the relay phase uses the selected millisecond duration and other relay phase timings remain unchanged.
- [x] 3.2 Keep pause and stop checks active during the configured feed-relay ON-time; verify a pause/stop de-energizes the relay early and normal completion turns it off at the selected duration.

## 4. Verification

- [x] 4.1 Run focused oil-feed parameter tests and build the ESP32-S3 firmware; verify both pass.
- [ ] 4.2 On hardware, select multiple OLED durations (including a decrease and increase), save and reboot, then measure the feed relay ON-time and oil output; verify observed duration matches the OLED setting and does not exceed 10 seconds.
