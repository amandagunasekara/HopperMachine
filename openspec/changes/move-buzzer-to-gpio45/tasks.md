# Tasks

## 1. Hardware precheck

- [x] 1.1 Confirm on the U5 schematic that the GPIO45 buzzer driver is active-HIGH (transistor) and has a pull-down or no pull-up on GPIO45. Verify by recording the driver part and the base or gate resistor network in the change notes before editing firmware.
  - Note (2026-11-13): user confirmed the driver is an active-HIGH transistor with a pull-down or no pull resistor on GPIO45 (no pull-up). Driver part number not yet recorded.

## 2. Pin and polarity constants

- [x] 2.1 In `include/shared.h`, change `PIN_BUZZER` from 0 to 45 without renaming it, and update its comment to "Audio Alarm Output (active-HIGH, U5 net Buzzer)". Verify with `grep -n "PIN_BUZZER" include/shared.h`, which should show `= 45`.
- [x] 2.2 In `include/shared.h`, add `BUZZER_ON = HIGH` and `BUZZER_OFF = LOW` next to `PIN_BUZZER`. Verify that the header still compiles in task 4.1.

## 3. Call sites

- [x] 3.1 In `src/main.cpp` setup, initialize the buzzer as `digitalWrite(PIN_BUZZER, BUZZER_OFF)`, then `pinMode(PIN_BUZZER, OUTPUT)`, then `digitalWrite(PIN_BUZZER, BUZZER_OFF)`. Verify by reading the block.
- [x] 3.2 In `src/machine_task.cpp` `pauseCheckpoint`, replace the buzzer silence writes with `BUZZER_OFF`, the snapshot with `digitalRead(PIN_BUZZER) == BUZZER_ON`, and the restore write with `BUZZER_ON`. Verify by reading the pause path end to end.
- [x] 3.3 In `triggerOrderCompleteBeep` and `signalPreheatingComplete`, replace beep-on writes with `BUZZER_ON` and beep-off writes with `BUZZER_OFF`, keeping all timings. Verify that the timings still read 400/200 ms and 150/120 ms.
- [x] 3.4 Update the stale "GPIO 0" comment on `triggerOrderCompleteBeep` to "GPIO45". Verify with `grep -n "GPIO 0" src/` returning no buzzer reference.
- [x] 3.5 Check that no raw level remains on the buzzer. Verify that `grep -nE "PIN_BUZZER[^;]*\b(HIGH|LOW)\b" src include` returns nothing and `grep -n "PIN_BUZZER" src include` shows only `BUZZER_ON` or `BUZZER_OFF` at every write and read.

## 4. Build and flash

- [x] 4.1 Build with `pio run -e esp32-s3-devkitc-1`. Verify that the build succeeds with no new warnings in the edited files.
- [x] 4.2 Run the existing native tests with `pio test -e native` (pure logic, should be unaffected). Verify that all tests pass, or record why the environment blocks them.
  - Note (2026-11-13): 6 suites passed (maintenance_control, oil_feed_control, preheat_bypass_control, preheat_control, quick_reorder, temp_sensor_math). 6 suites errored with `WinError 4551` (Application Control policy blocking the test executable), not test failures. None of the native tests include `shared.h` or buzzer code.
- [ ] 4.3 Before flashing, confirm that the edits are on disk and in the build: re-grep the sources and check that the `firmware.bin` timestamp is newer than the last edit. Then flash with `--upload-port COM7`.

## 5. Bench verification on the U5 board

- [ ] 5.1 Cold power-on and reset several times. Verify that the buzzer is silent through boot and the board boots from flash every time.
- [ ] 5.2 Run a preheat to completion, or bypass and complete an order. Verify the preheat-ready alert (three short beeps) and the order-complete alert (three long beeps) through GPIO45.
- [ ] 5.3 Pause during a beep and resume, then stop during an alert. Verify that the buzzer silences on pause and stop, comes back on resume when it was sounding, and stays silent when it was not.
- [ ] 5.4 Enter download mode with the BOOT button (GPIO0, `IO_ESP_PROG`) and flash. Verify that programming works and the firmware never toggles GPIO0 (scope or LED on `IO_ESP_PROG` during an alert).

## 6. Docs

- [x] 6.1 Regenerate or annotate `HopperMachine_Pin_CrossCheck.pdf` so the GPIO0 and GPIO45 rows show a match. Verify that the PDF's buzzer rows read "Match".
