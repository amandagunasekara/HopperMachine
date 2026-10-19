/**
 * Host unit tests for include/temp_sensor_math.h
 * Run with: pio test -e native
 *
 * PEC vectors were generated with an independent CRC-8 (poly 0x07)
 * implementation; 0x3AD2 / PEC 0x30 matches the Melexis datasheet example.
 */

#include <unity.h>
#include "temp_sensor_math.h"

void setUp() {}
void tearDown() {}

static void test_crc8_datasheet_vector() {
    const uint8_t buf[5] = {0xB4, 0x07, 0xB5, 0xD2, 0x3A};
    TEST_ASSERT_EQUAL_HEX8(0x30, mlxCrc8(buf, sizeof(buf)));
}

static void test_known_good_object_packet() {
    float c = -999.0f;
    TempErr e = mlxDecode(MLX90614_ADDR, MLX90614_REG_TOBJ1, 0xD2, 0x3A, 0x30, c);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TempErr::OK), static_cast<uint8_t>(e));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 28.01f, c);
}

static void test_known_good_pan_temperature() {
    float c = 0.0f;
    TempErr e = mlxDecode(MLX90614_ADDR, MLX90614_REG_TOBJ1, 0x24, 0x51, 0x4C, c);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TempErr::OK), static_cast<uint8_t>(e));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 142.29f, c);
}

static void test_known_good_ambient_packet() {
    float c = 0.0f;
    TempErr e = mlxDecode(MLX90614_ADDR, MLX90614_REG_TA, 0x3B, 0x3A, 0xD8, c);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TempErr::OK), static_cast<uint8_t>(e));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 24.99f, c);
}

static void test_corrupted_pec_rejected() {
    float c = 123.0f;
    TempErr e = mlxDecode(MLX90614_ADDR, MLX90614_REG_TOBJ1, 0xD2, 0x3A, 0x31, c);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TempErr::PEC), static_cast<uint8_t>(e));
    TEST_ASSERT_EQUAL_FLOAT(123.0f, c);  // Output untouched on failure
}

static void test_pec_bound_to_register() {
    // Same data + PEC but claimed to come from a different register -> mismatch
    float c = 0.0f;
    TempErr e = mlxDecode(MLX90614_ADDR, MLX90614_REG_TA, 0xD2, 0x3A, 0x30, c);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TempErr::PEC), static_cast<uint8_t>(e));
}

static void test_error_flag_rejected() {
    float c = 0.0f;
    TempErr e = mlxDecode(MLX90614_ADDR, MLX90614_REG_TOBJ1, 0xD2, 0xBA, 0xB9, c);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TempErr::FLAG), static_cast<uint8_t>(e));
}

static void test_out_of_range_high_rejected() {
    float c = 0.0f;  // raw 0x7FFF = 382.19 C
    TempErr e = mlxDecode(MLX90614_ADDR, MLX90614_REG_TOBJ1, 0xFF, 0x7F, 0xAB, c);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TempErr::RANGE), static_cast<uint8_t>(e));
}

static void test_out_of_range_low_rejected() {
    float c = 0.0f;  // raw 0x25B9 = -80.01 C
    TempErr e = mlxDecode(MLX90614_ADDR, MLX90614_REG_TOBJ1, 0xB9, 0x25, 0x0F, c);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(TempErr::RANGE), static_cast<uint8_t>(e));
}

static void test_raw_conversion() {
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -273.15f, mlxRawToC(0));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 28.01f, mlxRawToC(0x3AD2));
}

static void test_validity_rule() {
    TEST_ASSERT_FALSE(tempIsValid(0, 0, 5000));        // Never had a valid sample
    TEST_ASSERT_TRUE(tempIsValid(4000, 0, 4250));      // Fresh, no failures
    TEST_ASSERT_TRUE(tempIsValid(4000, 1, 4500));      // Single glitch tolerated
    TEST_ASSERT_TRUE(tempIsValid(4000, 2, 5000));      // Exactly 1000 ms old
    TEST_ASSERT_FALSE(tempIsValid(4000, 3, 4500));     // 3 consecutive failures
    TEST_ASSERT_FALSE(tempIsValid(4000, 0, 5001));     // Stale
    TEST_ASSERT_TRUE(tempIsValid(0xFFFFFF00u, 0, 0x00000010u));  // millis() wrap
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_crc8_datasheet_vector);
    RUN_TEST(test_known_good_object_packet);
    RUN_TEST(test_known_good_pan_temperature);
    RUN_TEST(test_known_good_ambient_packet);
    RUN_TEST(test_corrupted_pec_rejected);
    RUN_TEST(test_pec_bound_to_register);
    RUN_TEST(test_error_flag_rejected);
    RUN_TEST(test_out_of_range_high_rejected);
    RUN_TEST(test_out_of_range_low_rejected);
    RUN_TEST(test_raw_conversion);
    RUN_TEST(test_validity_rule);
    return UNITY_END();
}
