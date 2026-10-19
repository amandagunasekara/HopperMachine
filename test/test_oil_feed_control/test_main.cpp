#include <unity.h>
#include "oil_feed_control.h"

void setUp() {}
void tearDown() {}

static void test_duration_is_clamped_to_supported_bounds() {
    TEST_ASSERT_EQUAL_INT(100, oil_feed_control::clampDurationMs(-1));
    TEST_ASSERT_EQUAL_INT(100, oil_feed_control::clampDurationMs(0));
    TEST_ASSERT_EQUAL_INT(100, oil_feed_control::clampDurationMs(100));
    TEST_ASSERT_EQUAL_INT(10000, oil_feed_control::clampDurationMs(10000));
    TEST_ASSERT_EQUAL_INT(10000, oil_feed_control::clampDurationMs(10001));
}

static void test_duration_increments_and_decrements_in_100_ms_steps() {
    TEST_ASSERT_EQUAL_INT(200, oil_feed_control::increaseDurationMs(100));
    TEST_ASSERT_EQUAL_INT(600, oil_feed_control::increaseDurationMs(500));
    TEST_ASSERT_EQUAL_INT(10000, oil_feed_control::increaseDurationMs(10000));
    TEST_ASSERT_EQUAL_INT(100, oil_feed_control::decreaseDurationMs(100));
    TEST_ASSERT_EQUAL_INT(400, oil_feed_control::decreaseDurationMs(500));
    TEST_ASSERT_EQUAL_INT(100, oil_feed_control::decreaseDurationMs(100));
}

static void test_duration_formats_as_seconds_to_tenths() {
    char output[8];
    TEST_ASSERT_TRUE(oil_feed_control::formatDuration(output, sizeof(output), 100));
    TEST_ASSERT_EQUAL_STRING("0.1s", output);
    TEST_ASSERT_TRUE(oil_feed_control::formatDuration(output, sizeof(output), 500));
    TEST_ASSERT_EQUAL_STRING("0.5s", output);
    TEST_ASSERT_TRUE(oil_feed_control::formatDuration(output, sizeof(output), 10000));
    TEST_ASSERT_EQUAL_STRING("10.0s", output);
}

static void test_duration_formatting_rejects_missing_or_too_small_buffer() {
    char output[4];
    TEST_ASSERT_FALSE(oil_feed_control::formatDuration(nullptr, sizeof(output), 500));
    TEST_ASSERT_FALSE(oil_feed_control::formatDuration(output, 0, 500));
    TEST_ASSERT_FALSE(oil_feed_control::formatDuration(output, sizeof(output), 10000));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_duration_is_clamped_to_supported_bounds);
    RUN_TEST(test_duration_increments_and_decrements_in_100_ms_steps);
    RUN_TEST(test_duration_formats_as_seconds_to_tenths);
    RUN_TEST(test_duration_formatting_rejects_missing_or_too_small_buffer);
    return UNITY_END();
}
