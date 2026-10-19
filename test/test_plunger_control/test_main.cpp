#include <unity.h>
#include "plunger_control.h"

static void test_ccw_pwm_subtracts_drop() {
    TEST_ASSERT_EQUAL_INT(110, plunger_control::ccwPwm(150, 40));
    TEST_ASSERT_EQUAL_INT(90, plunger_control::ccwPwm(150, 60));
}

static void test_drop_at_or_above_cw_keeps_plunger_off() {
    TEST_ASSERT_EQUAL_INT(0, plunger_control::ccwPwm(150, 150));
    TEST_ASSERT_EQUAL_INT(0, plunger_control::ccwPwm(100, 120));
    TEST_ASSERT_EQUAL_INT(0, plunger_control::ccwPwm(0, 0));
}

static void test_zero_drop_matches_cw() {
    TEST_ASSERT_EQUAL_INT(150, plunger_control::ccwPwm(150, 0));
}

static void test_out_of_range_inputs_are_clamped() {
    TEST_ASSERT_EQUAL_INT(215, plunger_control::ccwPwm(300, 40));
    TEST_ASSERT_EQUAL_INT(150, plunger_control::ccwPwm(150, -5));
}

static void test_invalid_setting_uses_default_drop() {
    const int fallback = plunger_control::DEFAULT_CCW_PWM_DROP;
    TEST_ASSERT_EQUAL_INT(fallback, plunger_control::dropValue(0x00000000UL));
    TEST_ASSERT_EQUAL_INT(fallback, plunger_control::dropValue(0xFFFFFFFFUL));
    TEST_ASSERT_EQUAL_INT(fallback, plunger_control::dropValue(0x00000028UL));
    TEST_ASSERT_FALSE(plunger_control::isValidSetting(0xFFFFFFFFUL));
    TEST_ASSERT_EQUAL_UINT32(plunger_control::defaultSetting(),
                             plunger_control::normalizeSetting(0x12345678UL));
}

static void test_encode_decode_round_trip() {
    for (int value = 0; value <= 255; ++value) {
        const uint32_t raw = plunger_control::encodeDrop(value);
        TEST_ASSERT_TRUE(plunger_control::isValidSetting(raw));
        TEST_ASSERT_EQUAL_INT(value, plunger_control::dropValue(raw));
    }
}

static void test_adjustments_step_by_one_and_clamp() {
    using namespace plunger_control;
    TEST_ASSERT_EQUAL_INT(41, dropValue(increaseDrop(encodeDrop(40))));
    TEST_ASSERT_EQUAL_INT(39, dropValue(decreaseDrop(encodeDrop(40))));
    TEST_ASSERT_EQUAL_INT(0, dropValue(decreaseDrop(encodeDrop(0))));
    TEST_ASSERT_EQUAL_INT(255, dropValue(increaseDrop(encodeDrop(255))));
    TEST_ASSERT_EQUAL_INT(DEFAULT_CCW_PWM_DROP + 1, dropValue(increaseDrop(0xFFFFFFFFUL)));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_ccw_pwm_subtracts_drop);
    RUN_TEST(test_drop_at_or_above_cw_keeps_plunger_off);
    RUN_TEST(test_zero_drop_matches_cw);
    RUN_TEST(test_out_of_range_inputs_are_clamped);
    RUN_TEST(test_invalid_setting_uses_default_drop);
    RUN_TEST(test_encode_decode_round_trip);
    RUN_TEST(test_adjustments_step_by_one_and_clamp);
    return UNITY_END();
}
