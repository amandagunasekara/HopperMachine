/**
 * @file temp_sensor.cpp
 * @brief FreeRTOS task – Core 0 (Priority 4). MLX90614 pan temperature sampling.
 *
 * ┌─────────────────────────────────────────────────────────────────────┐
 * │  EVERY 250 ms                                                       │
 * │    read Tobj (0x07) + Ta (0x06) over Wire1 (repeated-start + PEC)  │
 * │    valid object read  → publish to g_shared, seq++, fails = 0      │
 * │    failed object read → fails++, remember failure class            │
 * │    fails >= 5 (max once / 2 s) → bus recovery                      │
 * │  EVERY 1 s                                                          │
 * │    [TEMP] obj=..C amb=..C OK|ERR(class) fails=.. recov=..          │
 * └─────────────────────────────────────────────────────────────────────┘
 *
 * The task keeps the authoritative state locally and copies it into
 * g_shared whenever the mutex is free, so a missed mutex only delays
 * publication by one sample – it never loses a failure or a sample.
 */

#include "temp_sensor.h"
#include <Wire.h>

// Timing / recovery thresholds (validity thresholds live in temp_sensor_math.h)
static const uint32_t SAMPLE_PERIOD_MS     = 250;
static const uint32_t LOG_EVERY_N_SAMPLES  = 4;     // 4 x 250 ms = 1 s
static const uint16_t RECOVERY_FAILS       = 5;
static const uint32_t RECOVERY_SPACING_MS  = 2000;
static const uint32_t STACK_REPORT_AFTER_MS = 10000;
static const uint32_t SENSOR_BUS_HZ        = 100000;

// Authoritative local state (owned by tempSensorTask only)
static float    s_objC          = 0.0f;
static float    s_ambC          = 0.0f;
static bool     s_ambOk         = false;
static uint32_t s_lastOkMs      = 0;
static uint32_t s_seq           = 0;
static uint16_t s_failCount     = 0;
static uint16_t s_recoveries    = 0;
static TempErr  s_lastErr       = TempErr::OK;
static uint32_t s_lastRecoveryMs = 0;

/**
 * @brief SMBus "Read Word" with PEC: [S][SA+W][reg][Sr][SA+R][LSB][MSB][PEC][P].
 */
static TempErr readRegister(uint8_t reg, float& outC) {
    Wire1.beginTransmission(MLX90614_ADDR);
    Wire1.write(reg);
    if (Wire1.endTransmission(false) != 0) {
        return TempErr::NACK;
    }

    size_t n = Wire1.requestFrom(static_cast<uint16_t>(MLX90614_ADDR), static_cast<size_t>(3), true);
    if (n < 3) {
        while (Wire1.available()) Wire1.read();
        return (n == 0) ? TempErr::NACK : TempErr::SHORT;
    }

    uint8_t lsb = Wire1.read();
    uint8_t msb = Wire1.read();
    uint8_t pec = Wire1.read();
    return mlxDecode(MLX90614_ADDR, reg, lsb, msb, pec, outC);
}

/**
 * @brief Frees a slave stuck mid-byte (SDA held low) and restarts the I2C peripheral.
 */
static void recoverBus() {
    Wire1.end();

    pinMode(PIN_SENSOR_SDA, INPUT_PULLUP);
    pinMode(PIN_SENSOR_SCL, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_SENSOR_SCL, HIGH);
    delayMicroseconds(10);

    // 9 clock pulses let the slave finish shifting out whatever byte it is stuck in
    for (int i = 0; i < 9; i++) {
        digitalWrite(PIN_SENSOR_SCL, LOW);
        delayMicroseconds(10);
        digitalWrite(PIN_SENSOR_SCL, HIGH);
        delayMicroseconds(10);
    }

    // STOP condition: SDA low -> SCL high -> SDA high
    pinMode(PIN_SENSOR_SDA, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_SENSOR_SCL, LOW);
    delayMicroseconds(10);
    digitalWrite(PIN_SENSOR_SDA, LOW);
    delayMicroseconds(10);
    digitalWrite(PIN_SENSOR_SCL, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_SENSOR_SDA, HIGH);
    delayMicroseconds(10);

    pinMode(PIN_SENSOR_SDA, INPUT);
    pinMode(PIN_SENSOR_SCL, INPUT);

    Wire1.begin(PIN_SENSOR_SDA, PIN_SENSOR_SCL, SENSOR_BUS_HZ);
}

/**
 * @brief Copies local state into g_shared (5 ms mutex timeout, retried next sample).
 */
static void publish() {
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(5)) != pdTRUE) return;
    g_shared.panTempC       = s_objC;
    g_shared.ambientTempC   = s_ambC;
    g_shared.tempLastOkMs   = s_lastOkMs;
    g_shared.tempSampleSeq  = s_seq;
    g_shared.tempFailCount  = s_failCount;
    g_shared.tempRecoveries = s_recoveries;
    g_shared.tempLastErr    = static_cast<uint8_t>(s_lastErr);
    xSemaphoreGive(g_sharedMutex);
}

/**
 * @brief Prints the 1 Hz [TEMP] status line as a single Serial write.
 */
static void printStatusLine(bool valid, uint32_t nowMs) {
    char buf[128];
    if (valid) {
        char amb[12];
        if (s_ambOk) snprintf(amb, sizeof(amb), "%.1fC", s_ambC);
        else         snprintf(amb, sizeof(amb), "--.-");
        snprintf(buf, sizeof(buf), "[TEMP] obj=%.1fC amb=%s OK fails=%u recov=%u\n",
                 s_objC, amb, s_failCount, s_recoveries);
    } else {
        char lastOk[24];
        if (s_lastOkMs == 0) snprintf(lastOk, sizeof(lastOk), "never");
        else snprintf(lastOk, sizeof(lastOk), "%.1fs ago",
                      static_cast<uint32_t>(nowMs - s_lastOkMs) / 1000.0f);
        snprintf(buf, sizeof(buf), "[TEMP] obj=--.- amb=--.- ERR(%s) fails=%u recov=%u last_ok=%s\n",
                 tempErrName(s_lastErr), s_failCount, s_recoveries, lastOk);
    }
    Serial.print(buf);
}

// ===============================================================================
//  PUBLIC API
// ===============================================================================

TempSnapshot tempSnapshotFrom(const SharedData& d, uint32_t nowMs) {
    TempSnapshot s;
    s.objC       = d.panTempC;
    s.ambC       = d.ambientTempC;
    s.seq        = d.tempSampleSeq;
    s.failCount  = d.tempFailCount;
    s.recoveries = d.tempRecoveries;
    s.lastErr    = static_cast<TempErr>(d.tempLastErr);
    s.ageMs      = (d.tempLastOkMs == 0) ? UINT32_MAX
                                         : static_cast<uint32_t>(nowMs - d.tempLastOkMs);
    s.valid      = tempIsValid(d.tempLastOkMs, d.tempFailCount, nowMs);
    return s;
}

bool tempSensorGet(TempSnapshot& out) {
    SharedData copy;
    if (xSemaphoreTake(g_sharedMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        out = TempSnapshot{};
        out.valid = false;
        out.ageMs = UINT32_MAX;
        return false;
    }
    copy = g_shared;
    xSemaphoreGive(g_sharedMutex);

    out = tempSnapshotFrom(copy, millis());
    return true;
}

// ===============================================================================
//  TASK ENTRY POINT: tempSensorTask (Pinned to Core 0, Priority 4)
// ===============================================================================

void tempSensorTask(void* pvParameters) {
    (void)pvParameters;
    Serial.println("[TempSensor] Task started on Core 0 at Priority 4 (250 ms sampling, 1 Hz log).");

    const uint32_t startMs  = millis();
    bool     stackReported  = false;
    bool     wasValid       = false;
    uint32_t sampleIndex    = 0;
    TickType_t lastWake     = xTaskGetTickCount();

    while (true) {
        // ── 1. Sample ───────────────────────────────────────────────────
        float obj = 0.0f, amb = 0.0f;
        TempErr objErr = readRegister(MLX90614_REG_TOBJ1, obj);
        TempErr ambErr = readRegister(MLX90614_REG_TA, amb);
        uint32_t nowMs = millis();

        if (objErr == TempErr::OK) {
            s_objC      = obj;
            s_lastOkMs  = (nowMs == 0) ? 1 : nowMs;   // 0 is reserved for "never"
            s_seq++;
            s_failCount = 0;
        } else {
            if (s_failCount < UINT16_MAX) s_failCount++;
            s_lastErr = objErr;
        }

        s_ambOk = (ambErr == TempErr::OK);
        if (s_ambOk) s_ambC = amb;

        // ── 2. Bus recovery (after the failure is counted) ───────────────
        if (s_failCount >= RECOVERY_FAILS &&
            (s_recoveries == 0 || static_cast<uint32_t>(nowMs - s_lastRecoveryMs) >= RECOVERY_SPACING_MS)) {
            recoverBus();
            s_lastRecoveryMs = millis();
            if (s_recoveries < UINT16_MAX) s_recoveries++;
        }

        // ── 3. Publish to shared telemetry ──────────────────────────────
        publish();

        // ── 4. Immediate transition lines ───────────────────────────────
        bool valid = tempIsValid(s_lastOkMs, s_failCount, nowMs);
        if (valid != wasValid) {
            if (valid) {
                Serial.printf("[TempSensor] Sensor OK (obj=%.1fC)\n", s_objC);
            } else {
                Serial.printf("[TempSensor] Sensor LOST: %s\n", tempErrName(s_lastErr));
            }
            wasValid = valid;
        }

        // ── 5. 1 Hz status line ─────────────────────────────────────────
        if (++sampleIndex % LOG_EVERY_N_SAMPLES == 0) {
            printStatusLine(valid, nowMs);
        }

        // ── 6. One-off stack margin report for bring-up ──────────────────
        if (!stackReported && static_cast<uint32_t>(nowMs - startMs) >= STACK_REPORT_AFTER_MS) {
            Serial.printf("[TempSensor] Stack high-water mark: %u bytes free\n",
                          static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
            stackReported = true;
        }

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
}
