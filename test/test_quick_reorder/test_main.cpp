#include <unity.h>
#include "quick_reorder.h"

static void test_no_production_yet_preheats() {
    using namespace quick_reorder;
    TEST_ASSERT_FALSE(shouldSkipPreheat(false, 0, 60000, true));
}

static void test_reorder_within_window_skips() {
    using namespace quick_reorder;
    TEST_ASSERT_TRUE(shouldSkipPreheat(true, 100000, 100000 + 180000, true));
    TEST_ASSERT_TRUE(shouldSkipPreheat(true, 100000, 100000, true));
}

static void test_window_edge_is_five_minutes() {
    using namespace quick_reorder;
    TEST_ASSERT_EQUAL_UINT32(300000, WINDOW_MS);
    TEST_ASSERT_TRUE(shouldSkipPreheat(true, 100000, 100000 + 300000, true));
    TEST_ASSERT_FALSE(shouldSkipPreheat(true, 100000, 100000 + 300001, true));
}

static void test_temp_check_off_preheats() {
    using namespace quick_reorder;
    TEST_ASSERT_FALSE(shouldSkipPreheat(true, 100000, 100000 + 60000, false));
}

static void test_window_survives_millis_wraparound() {
    using namespace quick_reorder;
    const uint32_t end = 0xFFFF0000u;  // 65.5 s before wrap
    TEST_ASSERT_TRUE(shouldSkipPreheat(true, end, end + 120000u, true));
    TEST_ASSERT_FALSE(shouldSkipPreheat(true, end, end + 400000u, true));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_no_production_yet_preheats);
    RUN_TEST(test_reorder_within_window_skips);
    RUN_TEST(test_window_edge_is_five_minutes);
    RUN_TEST(test_temp_check_off_preheats);
    RUN_TEST(test_window_survives_millis_wraparound);
    return UNITY_END();
}
