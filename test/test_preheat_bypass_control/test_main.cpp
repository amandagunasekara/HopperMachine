#include <unity.h>
#include "preheat_bypass_control.h"

void setUp() {}
void tearDown() {}

static void test_default_preheat_bypass_is_disabled() {
    const uint64_t defaultTag = preheat_bypass_control::defaultTag();
    TEST_ASSERT_TRUE(preheat_bypass_control::isValidTag(defaultTag));
    TEST_ASSERT_FALSE(preheat_bypass_control::isEnabled(defaultTag));
}

static void test_tagged_values_round_trip_both_settings() {
    const uint64_t disabledTag = preheat_bypass_control::tagFor(false);
    const uint64_t enabledTag = preheat_bypass_control::tagFor(true);

    TEST_ASSERT_TRUE(preheat_bypass_control::isValidTag(disabledTag));
    TEST_ASSERT_TRUE(preheat_bypass_control::isValidTag(enabledTag));
    TEST_ASSERT_FALSE(preheat_bypass_control::isEnabled(disabledTag));
    TEST_ASSERT_TRUE(preheat_bypass_control::isEnabled(enabledTag));
}

static void test_missing_or_invalid_legacy_value_normalizes_to_disabled() {
    TEST_ASSERT_EQUAL_UINT64(preheat_bypass_control::DISABLED_TAG,
                             preheat_bypass_control::normalizeTag(0));
    TEST_ASSERT_EQUAL_UINT64(preheat_bypass_control::DISABLED_TAG,
                             preheat_bypass_control::normalizeTag(UINT64_MAX));
    TEST_ASSERT_EQUAL_UINT64(preheat_bypass_control::DISABLED_TAG,
                             preheat_bypass_control::normalizeTag(0x12345678ULL));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_default_preheat_bypass_is_disabled);
    RUN_TEST(test_tagged_values_round_trip_both_settings);
    RUN_TEST(test_missing_or_invalid_legacy_value_normalizes_to_disabled);
    return UNITY_END();
}
