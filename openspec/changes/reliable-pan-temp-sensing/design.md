# Design

## Context

The firmware runs on an ESP32-S3 (Arduino-ESP32 2.0.17 on PlatformIO) with FreeRTOS tasks:

| Task | Core | Priority | Uses |
|---|---|---|---|
| `uartReceiveTask` | 0 | 2 | Pi UART1 |
| `displayTask` | 0 | 3 | OLED on `Wire` (GPIO8/9, 400 kHz) and joystick, refreshed every 50 ms |
| `machineTask` | 1 | 5 | Steppers driven by a busy `stepper.run()` + `taskYIELD()` loop |

The MLX90614 is on `Wire1` (GPIO1/2, 100 kHz). `Wire1` is started in `setup()`.

Today `machineTask` owns a global `Adafruit_MLX90614 mlx` and calls `readObjectTempC()` inline. It does this in `handleIdle` (every ~50 ms), `handleTempCheck`, the cooldown loop and `handleSpreadMoving`. It writes the value into `g_shared.panTempC` through `updateTelemetry()`, which takes the mutex with a 0-tick timeout. The Adafruit `read16()` ignores the PEC byte and returns `NAN` on any I2C error. The display renders `g_shared.panTempC` unconditionally. See proposal.md (Why) for the failures this causes. The requirements are in `specs/pan-temperature-sensing/spec.md`.

## Goals / Non-Goals

**Goals:**
- A single owner of `Wire1` and the sensor, decoupled from the state machine's blocking loops.
- One shared definition of "valid", used by the cycle, the display and the log alike.
- No I2C traffic on core 1, so stepper pulse timing is untouched.

**Non-Goals:**
- Filtering or smoothing the temperature (median, EMA). Raw validated samples are published.
- Changing emissivity or the 15 °C pour-drop threshold. (The pan window does change, from 140/160 °C to 135/145 °C; see D5.)
- The feed relay ON-time menu parameter and the reduced plunger PWM on the nozzle return pass. Both are handled in a separate change.
- Changing the Pi telemetry JSON schema.
- Fixing unchecked mutex take/give pairs outside the temperature paths.

## Decisions

### D1. Dedicated `tempSensorTask` on core 0, priority 4

The new module `temp_sensor.cpp` runs a task that samples every 250 ms with `vTaskDelayUntil`, prints the `[TEMP]` line every 4th sample (1 s), and runs bus recovery. It is the only code that touches `Wire1`.

- **Why core 0:** a failed I2C transaction can block for the Wire timeout (default 50 ms). That must never happen inside the stepper loops on core 1.
- **Why priority 4 (above display 3 and UART 2):** each wake-up is short (two ~1 ms transactions plus an occasional print). It then sleeps for most of the 250 ms. A higher priority keeps the 250 ms and 1 s cadences tight while the display spends tens of ms pushing a frame. The display and UART tasks lose at most a few ms per period.
- **Alternative rejected:** sampling inside `machineTask` loops (as today, but everywhere). This puts I2C latency into stepper timing and scatters sensor logic across the state machine.
- **Alternative rejected:** a FreeRTOS software timer. Timer callbacks run in the timer service task, and blocking I2C there would stall every other timer.

### D2. Own SMBus read with PEC instead of the Adafruit library

`read16()` is private, discards PEC and cannot report why a read failed. The module implements its own read on `Wire1`: `beginTransmission(0x5A)` → `write(reg)` → `endTransmission(false)` (repeated start) → `requestFrom(0x5A, 3)`. It then checks:
- CRC-8 (polynomial 0x07) over `[0xB4, reg, 0xB5, LSB, MSB]` matches the received PEC;
- the sensor's error flag (bit 15 of the object-temperature reading) is clear;
- the value lies in the range -70…380 °C after converting `raw × 0.02 − 273.15`.

Each failure is classified as `NACK`, `SHORT` (too few bytes), `PEC`, `FLAG` or `RANGE` for the log. Registers are 0x07 (Tobj1) and 0x06 (Ta).

`adafruit/Adafruit MLX90614 Library` is removed from `lib_deps`. BusIO stays because Adafruit SH110X/GFX need it.

- **Alternative rejected:** keep the library and only add health tracking. That leaves corrupted-but-ACKed packets undetected, which is the likely failure mode on a long, noisy cable near steppers.

### D3. Health state and a single validity function

New `SharedData` fields, written only by `tempSensorTask`:

| Field | Meaning |
|---|---|
| `panTempC` | Last valid object temperature. Existing field; it keeps feeding Pi telemetry unchanged |
| `ambientTempC` | Last valid ambient temperature |
| `tempLastOkMs` | `millis()` of the last valid sample; 0 = never |
| `tempSampleSeq` | Counter incremented on each valid sample |
| `tempFailCount` | Consecutive failures |
| `tempRecoveries` | Cumulative bus recoveries |
| `tempLastErr` | Failure class of the last failed read |

`temp_sensor.h` exposes `bool tempSensorGet(TempSnapshot& out)`. It copies these fields under `g_sharedMutex` (10 ms timeout, result checked) and computes:

`valid = tempLastOkMs != 0 && tempFailCount < 3 && (millis() - tempLastOkMs) <= 1000`

The display, the machine task and the log all call this. None of them re-derives validity.

- **Why also time-based:** if the task stalls or the mutex write is missed, age alone still marks the data stale.
- **Why `tempSampleSeq`:** consumers can wait for a reading taken after a given moment (D5) without comparing clocks.
- **Writer side:** the task takes the mutex with a 5 ms timeout and checks the result. If it misses, the fields are written on the next sample. This replaces `updateTelemetry()`'s temperature write and its 0-tick timeout.

### D4. Bus recovery

Recovery runs when `tempFailCount >= 5` and at least 2 s have passed since the last attempt. Steps:
1. `Wire1.end()`.
2. Drive SCL (GPIO2) as open-drain and pulse it 9 times at about 10 µs per half-period, with SDA released.
3. Generate a STOP condition (SDA low → SCL high → SDA high).
4. `Wire1.begin(PIN_SENSOR_SDA, PIN_SENSOR_SCL, 100000)`.

This frees a slave stuck mid-byte, the classic SDA-held-low lockup, and resets the ESP32 I2C peripheral state. `tempRecoveries` increments on every attempt. Recovery never blocks for more than a few ms, so a missing sensor just yields a recovery attempt every 2 s.

### D5. Machine-task consumption

All `mlx.*` calls and the `mlx` object are removed from `machine_task.cpp`.

- **`handleIdle`:** drops its inline sensor read. The background task covers it.
- **Window constants:** the inline `MIN_TEMP`/`MAX_TEMP` locals become file-level `MIN_PAN_TEMP_C = 135.0f` and `MAX_PAN_TEMP_C = 145.0f`. The cooldown loop uses the same constant, and the comments and log strings that hard-code 140/160 are updated.
- **`handleTempCheck`:** when temp check is disabled, it proceeds immediately with no wait and no retries (spec: validity must not affect the cycle). When enabled, it runs up to 4 attempts (`TEMP_CHECK_ATTEMPTS = 4`, `TEMP_CHECK_RETRY_MS = 1000`):
  1. Record `seq0 = tempSampleSeq`, then poll `tempSensorGet` every 50 ms for up to 1 s for a valid snapshot with `seq > seq0`.
  2. If it is valid and ≥ `MIN_PAN_TEMP_C`, stop retrying and continue to the window logic: cooldown if above `MAX_PAN_TEMP_C`, otherwise pour.
  3. Otherwise, record the failure reason (`SENSOR` or `COLD`) and log `[SM Step 4: TEMP_CHECK] Attempt n/4 not usable (<reason>, <value or err>) -> retrying in 1 s`. Then wait until 1 s after the attempt started, set `seq0` to the current `tempSampleSeq`, and repeat from step 1.
  4. After 4 failed attempts, log `Temp sensor unavailable (<err>) -> skipping pour` or `Pan below minimum (<t> C < 135 C) -> skipping pour`, according to the last reason, and set `skipPouring = true`.

  Every wait goes through a small helper that checks `stopRequested()` every 50 ms, so STOP/E-STOP is never delayed by more than 50 ms. Because `seq0` is reset each attempt, a retry never reuses a reading from an earlier attempt.
- **Cooldown loop:** each 500 ms iteration reads a snapshot. If it is invalid, it switches the relay OFF, logs a sensor-fault line, sets `skipPouring = true` and returns `true`. That bounds relay-ON time on sensor loss to about 1 s: the 500 ms loop period plus validity detection, since 3 failures take ~750 ms.
- **`handleSpreadMoving`:** `before` is the current snapshot (valid and age ≤ 500 ms) at entry. `after` waits up to 1 s for a valid sample with `seq` greater than the value recorded when the plunger stopped. If either is missing and temp check is on, the pour is valid and the log says `[POUR RESULT] Pour UNVERIFIED (temp sensor unavailable)`. The old `tempBeforePour - 20` substitution goes away.
- **`updateTelemetry()`:** keeps updating step positions only. Its `tempC` parameter and default argument are removed.

### D6. Display

`drawStatusScreen` calls `tempSensorGet` and shows only the object temperature: `TEMP: %.1fC` when valid, otherwise `TEMP: ERR`. Ambient temperature and health counters are deliberately left off the OLED for space; they are in the Serial log (D7). The file-header layout comment is updated to match. No other rows move.

### D7. Log format

There is one line per second from `tempSensorTask`, built in a local buffer and emitted with a single `Serial.print`. HardwareSerial's per-call lock then keeps it from being interleaved mid-line with other tasks' output.
- Valid: `[TEMP] obj=152.3C amb=31.2C OK fails=0 recov=0`
- Invalid: `[TEMP] obj=--.- amb=--.- ERR(<class>) fails=14 recov=2 last_ok=3.5s ago`, or `last_ok=never` when there has been no valid reading yet.

OK→ERR and ERR→OK transitions also print one immediate line (`[TempSensor] Sensor LOST: <class>` / `[TempSensor] Sensor OK`), so outages show up in the log at once rather than on the next 1 s line.

## Risks / Trade-offs

- **[Risk] A permanently dead sensor with temp check ON makes the machine cycle without ever pouring, by the user's choice of "skip pour, keep running".**
  → Mitigation: the OLED shows `TEMP: ERR`, the log prints the cause every second, and Step 4 names the sensor rather than "pan too cold".
- **[Risk] Stricter PEC/flag validation may reject readings the old code accepted, so the sensor could look worse than before on a marginal bus.**
  → Mitigation: that is the intended, truthful result. The `ERR(PEC)` class in the log points at signal integrity (pull-ups, cable) rather than firmware.
- **[Risk] Bit-banging GPIO1/2 during recovery could glitch other devices on the bus.**
  → Mitigation: Wire1 is dedicated to the MLX90614; nothing else is on it.
- **[Trade-off] Values seen by the cycle can be up to ~250 ms old (one sample period), not read on demand.**
  → Mitigation: TEMP_CHECK and the post-pour reading wait for a sample taken after the relevant moment (`seq`), so decisions never use pre-event data.
- **[Risk] An extra task and stack (4096 B).**
  → Mitigation: the S3 has ample heap. Use `uxTaskGetStackHighWaterMark` during bring-up to confirm the margin.
- **[Trade-off] Retries can add up to about 4 s to a pass: the first attempt waits up to 1 s, then 3 retries 1 s apart.**
  → `windowStartTime` is set before Step 4, so the retry time comes out of the cook window rather than lengthening the cycle. With the default 20 s cook time this leaves ample margin. If the cook time is set very short, the remaining wait simply shrinks to zero.
- **[Risk] The 135–145 °C window is half as wide as the old 140–160 °C one, so passes will hit cooldown or retries more often, and burner overshoot may cause frequent air-relay cycling.**
  → Mitigation: the thresholds are named constants. The 1 Hz log shows how the pan temperature moves through the cycle, so the window can be retuned on the machine.
- **[Risk] The Pi still receives the last valid `temp` when the sensor is invalid, which may look plausible.**
  → Accepted for protocol compatibility; flagged as a follow-up.

## Migration Plan

- This is a firmware-only change. Flash with `pio run -t upload`. There is no EEPROM layout change, so stored parameters are preserved.
- **Rollback:** reflash the previous build.
- **Bring-up check:** on the UART-labelled port at 115200, confirm the `[TEMP]` lines at 1 Hz. If they show `ERR(NACK)` from boot, the problem is wiring or power, not firmware.

## Open Questions

- The thresholds are named constants in `temp_sensor.cpp` and may be tuned on the machine without changing the design: 250 ms sample period, 3-failure invalid threshold, 1 s staleness, 5-failure recovery trigger and 2 s recovery spacing.
- Whether the Pi should eventually receive a sensor-health field is a separate protocol change.
