/**
 * @file temp_sensor_math.h
 * @brief Pure, hardware-free MLX90614 SMBus decoding helpers.
 *
 * No Arduino / FreeRTOS dependencies so these can be unit tested on the host
 * with `pio test -e native`.
 *
 *   - CRC-8 (polynomial 0x07) used by the SMBus Packet Error Code (PEC)
 *   - PEC check over [SA_W, reg, SA_R, LSB, MSB]
 *   - Raw register -> degrees Celsius conversion
 *   - Error-flag and datasheet range validation
 */

#pragma once

#include <stdint.h>
#include <stddef.h>

// Failure class of a single sensor read (TempErr::OK = valid reading)
enum class TempErr : uint8_t {
    OK = 0,
    NACK,   // Device did not acknowledge (address or register phase)
    SHORT,  // Fewer than 3 bytes received
    PEC,    // Packet Error Code mismatch (corrupted transfer)
    FLAG,   // Sensor error flag (bit 15) set
    RANGE   // Converted value outside -70..380 C
};

static const uint8_t MLX90614_ADDR      = 0x5A;
static const uint8_t MLX90614_REG_TA    = 0x06;  // Ambient (die) temperature
static const uint8_t MLX90614_REG_TOBJ1 = 0x07;  // Object temperature
static const float   MLX90614_MIN_C     = -70.0f;
static const float   MLX90614_MAX_C     = 380.0f;

inline const char* tempErrName(TempErr e) {
    switch (e) {
        case TempErr::OK:    return "OK";
        case TempErr::NACK:  return "NACK";
        case TempErr::SHORT: return "SHORT";
        case TempErr::PEC:   return "PEC";
        case TempErr::FLAG:  return "FLAG";
        case TempErr::RANGE: return "RANGE";
    }
    return "?";
}

/**
 * @brief SMBus CRC-8 (x^8 + x^2 + x + 1, init 0x00, MSB first).
 */
inline uint8_t mlxCrc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0;
    while (len--) {
        crc ^= *data++;
        for (uint8_t i = 0; i < 8; i++) {
            crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x07)
                               : static_cast<uint8_t>(crc << 1);
        }
    }
    return crc;
}

/**
 * @brief Verifies the PEC of a "Read Word" transaction.
 *        PEC covers: SA+W, command, SA+R, data LSB, data MSB.
 */
inline bool mlxPecOk(uint8_t addr, uint8_t reg, uint8_t lsb, uint8_t msb, uint8_t pec) {
    const uint8_t buf[5] = {
        static_cast<uint8_t>(addr << 1),
        reg,
        static_cast<uint8_t>((addr << 1) | 1),
        lsb,
        msb
    };
    return mlxCrc8(buf, sizeof(buf)) == pec;
}

/**
 * @brief Converts a raw RAM temperature word (0.02 K/LSB) to degrees Celsius.
 */
inline float mlxRawToC(uint16_t raw) {
    return static_cast<float>(raw) * 0.02f - 273.15f;
}

/**
 * @brief Validates and decodes one 3-byte read (LSB, MSB, PEC).
 * @param outC Written only when the result is TempErr::OK.
 */
inline TempErr mlxDecode(uint8_t addr, uint8_t reg,
                         uint8_t lsb, uint8_t msb, uint8_t pec,
                         float& outC) {
    if (!mlxPecOk(addr, reg, lsb, msb, pec)) return TempErr::PEC;

    const uint16_t raw = static_cast<uint16_t>(lsb) | (static_cast<uint16_t>(msb) << 8);
    if (raw & 0x8000) return TempErr::FLAG;

    const float c = mlxRawToC(raw);
    if (c < MLX90614_MIN_C || c > MLX90614_MAX_C) return TempErr::RANGE;

    outC = c;
    return TempErr::OK;
}

// Sensor health thresholds (single definition of "valid")
static const uint16_t TEMP_INVALID_FAILS = 3;     // Consecutive failures -> invalid
static const uint32_t TEMP_STALE_MS      = 1000;  // No valid sample for longer -> invalid

/**
 * @brief The one validity rule shared by the cycle, the display and the log.
 * @param lastOkMs millis() of the last valid sample, 0 = never.
 */
inline bool tempIsValid(uint32_t lastOkMs, uint16_t failCount, uint32_t nowMs) {
    if (lastOkMs == 0) return false;
    if (failCount >= TEMP_INVALID_FAILS) return false;
    return static_cast<uint32_t>(nowMs - lastOkMs) <= TEMP_STALE_MS;
}
