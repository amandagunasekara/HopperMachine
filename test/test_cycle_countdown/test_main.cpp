#include <unity.h>
#include "cycle_countdown.h"

static void test_no_window_has_nothing_remaining() {
    using namespace cycle_countdown;
    TEST_ASSERT_EQUAL_UINT32(0, remainingMs(5000, 1000, 0, 0, false, 0));
}

static void test_countdown_runs_from_start_to_end() {
    using namespace cycle_countdown;
    TEST_ASSERT_EQUAL_UINT32(15000, remainingMs(1000, 1000, 15000, 0, false, 0));
    TEST_ASSERT_EQUAL_UINT32(8000, remainingMs(8000, 1000, 15000, 0, false, 0));
    TEST_ASSERT_EQUAL_UINT32(0, remainingMs(16000, 1000, 15000, 0, false, 0));
    TEST_ASSERT_EQUAL_UINT32(0, remainingMs(20000, 1000, 15000, 0, false, 0));
}

static void test_completed_pause_does_not_count_down() {
    using namespace cycle_countdown;
    // 7 s active, then 30 s paused, then 1 s active.
    TEST_ASSERT_EQUAL_UINT32(7000, remainingMs(39000, 1000, 15000, 30000, false, 0));
}

static void test_ongoing_pause_freezes_countdown() {
    using namespace cycle_countdown;
    // Paused at 8000 with 8 s remaining.
    TEST_ASSERT_EQUAL_UINT32(8000, remainingMs(8000, 1000, 15000, 0, true, 8000));
    TEST_ASSERT_EQUAL_UINT32(8000, remainingMs(38000, 1000, 15000, 0, true, 8000));
}

static void test_countdown_survives_millis_wraparound() {
    using namespace cycle_countdown;
    const uint32_t start = 0xFFFFF000u;  // 4096 ms before wrap
    TEST_ASSERT_EQUAL_UINT32(5904, remainingMs(start + 9096u, start, 15000, 0, false, 0));
}

static void test_active_elapsed_excludes_pauses() {
    using namespace cycle_countdown;
    TEST_ASSERT_EQUAL_UINT32(83000, activeElapsedMs(84000, 1000, 0, false, 0));
    TEST_ASSERT_EQUAL_UINT32(53000, activeElapsedMs(84000, 1000, 30000, false, 0));
    // Ongoing pause since 60000 freezes the elapsed time.
    TEST_ASSERT_EQUAL_UINT32(59000, activeElapsedMs(90000, 1000, 0, true, 60000));
}

static void test_display_seconds_round_up() {
    using namespace cycle_countdown;
    TEST_ASSERT_EQUAL_UINT32(15, displaySeconds(15000));
    TEST_ASSERT_EQUAL_UINT32(15, displaySeconds(14001));
    TEST_ASSERT_EQUAL_UINT32(14, displaySeconds(14000));
    TEST_ASSERT_EQUAL_UINT32(1, displaySeconds(1));
    TEST_ASSERT_EQUAL_UINT32(0, displaySeconds(0));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_no_window_has_nothing_remaining);
    RUN_TEST(test_countdown_runs_from_start_to_end);
    RUN_TEST(test_completed_pause_does_not_count_down);
    RUN_TEST(test_ongoing_pause_freezes_countdown);
    RUN_TEST(test_countdown_survives_millis_wraparound);
    RUN_TEST(test_active_elapsed_excludes_pauses);
    RUN_TEST(test_display_seconds_round_up);
    return UNITY_END();
}
