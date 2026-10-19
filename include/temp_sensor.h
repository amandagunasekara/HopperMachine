/**
 * @file temp_sensor.h
 * @brief MLX90614 pan temperature sensor – background sampling task (Core 0).
 *
 * TempSensorTask is the ONLY code that touches Wire1. It samples every 250 ms,
 * validates each read (PEC, error flag, range), tracks sensor health, recovers
 * a stuck bus and prints a [TEMP] status line to Serial once per second.
 *
 * Everyone else reads the result through tempSensorGet() / tempSnapshotFrom(),
 * which apply the single validity rule (tempIsValid in temp_sensor_math.h).
 */

#pragma once

#include "shared.h"
#include "temp_sensor_math.h"

struct TempSnapshot {
    bool     valid;       // Sensor currently valid (fresh, not failing)
    float    objC;        // Last VALID object temperature (meaningless if never valid)
    float    ambC;        // Last VALID ambient temperature
    uint32_t ageMs;       // Time since last valid sample; UINT32_MAX if never
    uint32_t seq;         // Valid-sample counter (use to wait for a newer reading)
    uint16_t failCount;   // Consecutive failed reads
    uint16_t recoveries;  // Cumulative bus recoveries
    TempErr  lastErr;     // Failure class of the last failed read
};

/**
 * @brief FreeRTOS task entry point (Core 0, Priority 4).
 */
void tempSensorTask(void* pvParameters);

/**
 * @brief Builds a snapshot from an already-copied SharedData (no locking).
 */
TempSnapshot tempSnapshotFrom(const SharedData& d, uint32_t nowMs);

/**
 * @brief Thread-safe snapshot of the sensor state.
 * @return false if g_sharedMutex could not be taken within 10 ms
 *         (out is then marked invalid and must not be acted on).
 */
bool tempSensorGet(TempSnapshot& out);
