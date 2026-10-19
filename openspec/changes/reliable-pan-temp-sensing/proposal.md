# Proposal

## Why

The OLED shows `TEMP: 0.0C` and never updates when the MLX90614 does not answer on Wire1. The firmware drops failed (`NAN`) reads without a trace, so a dead sensor looks the same as a cold pan. With the temperature check ON, every cycle then skips its pour with no explanation. Temperature is also sampled only in IDLE, TEMP_CHECK and around the pour. During motion and cooking the reading is stale, and there is no continuous log to diagnose the sensor from.

## What Changes

- Move all MLX90614 access into a dedicated background sensor task that samples on a fixed period in every machine state. This task becomes the only user of Wire1, and the machine task stops calling the sensor directly.
- Check every reading before accepting it: the SMBus checksum (PEC), the sensor's error flag and the datasheet range. Retry failed reads, and recover a stuck bus by re-initialising Wire1, including clocking out a slave that is holding SDA low.
- Track sensor health: whether the latest reading is valid, its age, consecutive failures and recovery count. Publish this to shared telemetry next to the temperature.
- Print one temperature status line on the debug Serial port every 1 s, in every machine state, including when the sensor is failing.
- Show only the pan (object) temperature on the OLED STATUS screen, because of the OLED's limited space: `TEMP: 152.3C` when valid, `TEMP: ERR` when not. It never shows a frozen `0.0C`. Ambient temperature and health counters appear only in the Serial log.
- Change the pan temperature window from 140–160 °C to **135–145 °C**. Above 145 °C triggers forced-air cooldown; below 135 °C counts as too cold.
- Retry TEMP_CHECK instead of deciding on the first reading. With temp check ON, an invalid reading or one below 135 °C is retried up to 3 more times, 1 s apart. The pour is skipped only if every attempt fails; the machine keeps running and the log states the reason (sensor unavailable, or below minimum). The forced-air cooldown loop stops and releases the relay if the sensor fails mid-cooldown, instead of waiting forever with the relay ON.
- Pour verification (the temperature drop check) uses the shared readings. If the sensor is unavailable it keeps today's "assume valid" result and logs the pour as unverified.
- Remove the now-unused Adafruit MLX90614 library dependency.

## Capabilities

### New Capabilities
- `pan-temperature-sensing`: background sampling, validation, health tracking and bus recovery for the MLX90614 pan sensor. Also covers the periodic Serial temperature log, the OLED temperature/status display, and how the cooking cycle behaves when the sensor is unavailable.

### Modified Capabilities
<!-- None: no specs exist under openspec/specs/ yet. -->

## Impact

- **Code**:
  - New sensor module: `include/temp_sensor.h` and `src/temp_sensor.cpp`.
  - `src/machine_task.cpp`: remove the `mlx` object and every direct read; TEMP_CHECK (with retries and the 135/145 °C window), cooldown and pour verification consume the shared readings; `updateTelemetry` stops writing temperature.
  - `src/main.cpp`: create the sensor task; initialise the new telemetry fields.
  - `include/shared.h`: new `SharedData` fields and the sensor task handle.
  - `src/display_task.cpp`: temperature row shows the object temperature or `ERR`.
- **Dependencies**: drop `adafruit/Adafruit MLX90614 Library` from `platformio.ini`. Adafruit BusIO stays because the display uses it.
- **Runtime**: one extra FreeRTOS task on core 0 (low priority, about 4 KB stack). The task does no blocking I2C work on core 1, so stepper timing is unaffected.
- **Pi UART protocol**: unchanged. The `temp` field carries the last valid reading, as today.
- **Out of scope**:
  - Hardware faults (wiring, pull-ups, supply variant). These can only be diagnosed with the new log.
  - The unrelated unchecked `xSemaphoreTake`/`xSemaphoreGive` pairs elsewhere in `machine_task.cpp`.
  - The feed relay ON-time menu parameter and the reduced plunger PWM on the nozzle return pass. These are handled in a separate change.
