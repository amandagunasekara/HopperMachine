# Tasks

## 1. Shared data and build setup

- [x] 1.1 Add `ambientTempC`, `tempLastOkMs`, `tempSampleSeq`, `tempFailCount`, `tempRecoveries` and `tempLastErr` to `SharedData`, and declare `g_tempTaskHandle` in `include/shared.h`. Define the handle and zero-initialise the new fields in `setup()` in `src/main.cpp`. Verify that `pio run -e esp32-s3-devkitc-1` builds.
- [x] 1.2 Remove `adafruit/Adafruit MLX90614 Library` from `lib_deps` in `platformio.ini`. Add an `[env:native]` (platform `native`, Unity) for host unit tests. Verify that `pio run -e esp32-s3-devkitc-1` still resolves dependencies; it will fail to compile until 3.1 removes `#include <Adafruit_MLX90614.h>`, so do 3.1 in the same sitting.

## 2. Sensor module

- [x] 2.1 Create `include/temp_sensor_math.h` with pure, hardware-free functions:
  - CRC-8 (polynomial 0x07);
  - PEC check over `[0xB4, reg, 0xB5, LSB, MSB]`;
  - raw → °C conversion;
  - error-flag and -70…380 °C range checks returning a failure class (`OK`/`PEC`/`FLAG`/`RANGE`).

  Add `test/test_temp_sensor_math/test_main.cpp` with Unity cases: a known-good packet, a corrupted PEC, the error flag set, out-of-range high and low, and conversion of a known raw value. Verify that `pio test -e native` passes.
- [x] 2.2 Create `include/temp_sensor.h` (the `TempSnapshot` struct, `tempSensorTask` and `tempSensorGet`) and `src/temp_sensor.cpp`. Implement the SMBus read on `Wire1` with repeated start, `requestFrom(0x5A, 3)`, `NACK`/`SHORT` classification and the 2.1 checks, for registers 0x07 and 0x06 (design D2). Verify that `pio run -e esp32-s3-devkitc-1` builds.
- [x] 2.3 Implement the 250 ms `vTaskDelayUntil` sampling loop:
  - publish valid samples to `g_shared` under the mutex (5 ms timeout, result checked);
  - increment `tempSampleSeq`;
  - maintain `tempFailCount` and `tempLastErr`;
  - compute validity in `tempSensorGet` (design D3: fewer than 3 failures and age ≤ 1000 ms).

  Verify that the build succeeds and that a code read confirms `g_shared.panTempC` is only ever written with validated values.
- [ ] 2.4 Implement bus recovery (design D4): trigger at ≥5 consecutive failures, at least 2 s apart; `Wire1.end()`, 9 SCL pulses, STOP, `Wire1.begin(1, 2, 100000)`; increment `tempRecoveries`. Verify on hardware: unplug the sensor and confirm in the 1 Hz log that `recov` rises by about 1 every 2 s. Replug it and confirm `OK` returns without a reboot. **Status: code implemented and builds; awaiting on-hardware verification.**
- [ ] 2.5 Implement the 1 Hz `[TEMP]` status line and the immediate OK↔LOST transition lines (design D7), each emitted as a single `Serial.print` of a pre-formatted buffer. Verify on hardware that lines appear once per second in IDLE, during a running cycle and in FAULT, with both the valid and invalid formats. **Status: code implemented and builds; awaiting on-hardware verification.**
- [ ] 2.6 Create the task in `setup()` after `Wire1.begin` and the mutex creation: `xTaskCreatePinnedToCore(tempSensorTask, "TempSensorTask", 4096, nullptr, 4, &g_tempTaskHandle, 0)`. Add a one-off stack high-water-mark print after the first 10 s. Verify on hardware that the stack high-water mark is at least 1 KB and that the OLED and joystick stay responsive. **Status: code implemented and builds; awaiting on-hardware verification.**

## 3. Machine task integration

- [x] 3.1 Remove `#include <Adafruit_MLX90614.h>`, the `mlx` object, the `mlx.begin` block in `initHardware()`, and the inline read in `handleIdle()`. Drop the `tempC` parameter from `updateTelemetry()` and update its prototype and call sites. Verify that the firmware builds with `grep -n "mlx" src/machine_task.cpp` returning nothing.
- [x] 3.2 Replace the inline `MIN_TEMP`/`MAX_TEMP` locals with file-level `MIN_PAN_TEMP_C = 135.0f` and `MAX_PAN_TEMP_C = 145.0f` (design D5). Update every comment and log string that says 140/160: lines 62–63, 607–609, 679–684 and 1107 of `machine_task.cpp`. Verify that the firmware builds and that `grep -nE "140|160" src/machine_task.cpp` returns no temperature references.
- [ ] 3.3 Rework `handleTempCheck` into the 4-attempt retry loop (design D5):
  - temp check OFF: proceed immediately, with no wait or retries;
  - attempt 1: wait up to 1 s for a valid snapshot with `seq` greater than the entry value;
  - an attempt is not usable when the reading is invalid or below 130 °C; retry up to 3 more times, 1 s apart, each requiring a new `seq`, and log every failed attempt;
  - first usable reading: continue to cooldown (above 145 °C) or the pour;
  - all 4 failed: log the last reason (sensor unavailable or below minimum), skip the pour, and continue without FAULT;
  - check `stopRequested()` every 50 ms during every wait.

  Verify on hardware, with temp check ON:
  - cover the sensor's view for about 2 s at Step 4, then uncover it; confirm the log shows a failed attempt followed by a successful one and the pour proceeds;
  - unplug the sensor; confirm 4 attempts are logged, the pour is skipped with a sensor-unavailable reason, and the carousel continues;
  - press STOP during the retries; confirm the cycle stops within about 50 ms.

  With temp check OFF and the sensor unplugged, verify the pour proceeds with no retry delay.

  **Status: code implemented and builds; awaiting on-hardware verification.**
- [ ] 3.4 Rework the cooldown loop to use `tempSensorGet` and `MAX_PAN_TEMP_C`: relay ON above 145 °C, OFF at or below 145 °C. On an invalid snapshot, set the relay LOW, log a sensor-fault line, set `skipPouring = true` and return `true`. Verify on hardware: aim the sensor at a >145 °C surface and confirm GPIO40 (the air relay) goes HIGH and then LOW once the reading falls to 145 °C or below. Repeat, unplug the sensor mid-cooldown, and confirm GPIO40 goes LOW within 1 s and the cycle continues.

  **Status: code implemented and builds; awaiting on-hardware verification.**
- [ ] 3.5 Rework the before/after pour readings in `handleSpreadMoving` (design D5):
  - before: valid and age ≤ 500 ms;
  - after: a new `seq` after the plunger stops, within 1 s;
  - either missing with temp check ON: the pour is valid and logged as `UNVERIFIED`.

  Remove the `tempBeforePour - 20` substitution. Verify on hardware that a normal pour logs the measured drop and that a pour with the sensor unplugged logs `UNVERIFIED`.

  **Status: code implemented and builds; awaiting on-hardware verification.**
- [x] 3.6 Update the `machine_task.cpp` file-header comments that describe MLX reads on Wire1, so they point at the background sensor task. Verify by reading the header.
- [ ] 3.7 Set the production pan window to 130–145 °C (decided 2026-10-22): change `MIN_PAN_TEMP_C` to `130.0f`, and restore `MAX_PAN_TEMP_C` to `145.0f`. It is currently `200.0f` in the code, which disables production cooling. Remove the commented-out alternative line, and update comments and log strings that say 135. Verify the firmware builds, and on hardware that a pan at 130–134 °C is now poured while a pan above 145 °C triggers cooling.

## 4. Display

- [ ] 4.1 Change the `drawStatusScreen` temperature row to use `tempSensorGet`: show only the object temperature, `TEMP: %.1fC`, when valid, and `TEMP: ERR` otherwise. Show no ambient value or health counters. Update the layout comment at the top of `src/display_task.cpp`. Verify on hardware that the OLED shows the live value changing during carousel motion, and `TEMP: ERR` within about 1 s of unplugging the sensor. **Status: code implemented and builds; awaiting on-hardware verification.**

## 5. Integration check

- [ ] 5.1 Run a full order (at least 3 hoppers) with temp check ON and a healthy sensor. Confirm that:
  - the `[TEMP]` log runs at 1 Hz throughout;
  - the OLED temperature updates in every state;
  - every pour happens with the pan between 130 °C and 145 °C;
  - pour verification logs real drops;
  - Pi telemetry `temp` values match the log;
  - stepper motion is not audibly or visibly different from the previous firmware.
- [ ] 5.2 Repeat with the sensor disconnected from boot. Confirm that:
  - the boot log shows `ERR(NACK)` with `last_ok=never`;
  - the OLED shows `TEMP: ERR`;
  - each pass logs 4 failed attempts, then skips the pour with a sensor-unavailable reason;
  - the machine never enters FAULT for the sensor;
  - reconnecting restores `OK` without a reboot.
