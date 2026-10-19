# Tasks

## 1. Persisted Setting and Configuration Menu

- [x] 1.1 Add the tagged preheating-bypass setting to the EEPROM-backed parameters, default it to OFF, migrate absent or invalid legacy values to OFF without changing other settings, and verify both migration behavior and that the struct fits the 64-byte EEPROM allocation.
- [x] 1.2 Add the ON/OFF setting to the scrollable configuration menu and wire it into existing edit, discard, and SET & SAVE behavior; verify menu navigation, edit gating, persistence, and BACK behavior with configuration-menu tests.

## 2. Production Flow and OLED

- [x] 2.1 Gate the preheating sequence on the saved bypass setting; verify bypass OFF retains the existing sequence when per-cycle temperature checks are OFF, while bypass ON skips all preheating work and retains the normal production notch reference.
- [x] 2.2 Render "Pre-Heating Mode" on the active preheat details page; verify the title and existing pan readouts/reminder remain legible on the OLED.
- [x] 2.3 Add the approximately one-second "Exiting PRE-HEATING" transition after successful preheating and after bypass, with cooperative pause, stop, and fault handling; verify production cannot start while a control request is pending.

## 3. Verification

- [ ] 3.1 Run focused preheating and configuration-menu tests, the full native test suite, the ESP32-S3 firmware build, and strict OpenSpec validation; resolve any failures.
- [ ] 3.2 Verify the setting migration, both bypass modes, normal production notch referencing, and OLED transitions on hardware under supervised, safe conditions, with no batter in the machine.
