#include <unity.h>
#include "order_progress.h"

static void test_accepted_pours_count_up_to_target() {
    using namespace order_progress;
    TEST_ASSERT_EQUAL_INT(1, countAfterAcceptedPour(0, 50));
    TEST_ASSERT_EQUAL_INT(50, countAfterAcceptedPour(49, 50));
    TEST_ASSERT_EQUAL_INT(50, countAfterAcceptedPour(50, 50));
    TEST_ASSERT_EQUAL_INT(0, countAfterAcceptedPour(0, 0));
}

static void test_pouring_stops_at_target() {
    using namespace order_progress;
    TEST_ASSERT_TRUE(shouldPour(0, 3));
    TEST_ASSERT_TRUE(shouldPour(2, 3));
    TEST_ASSERT_FALSE(shouldPour(3, 3));
    TEST_ASSERT_FALSE(shouldPour(4, 3));
    TEST_ASSERT_FALSE(shouldPour(0, 0));
}

static void test_order_completes_only_when_queue_is_empty() {
    using namespace order_progress;
    const int stillCooking[QUEUE_SLOTS] = {0, 1, 1};
    const int lastAtStation3[QUEUE_SLOTS] = {0, 0, 1};
    const int empty[QUEUE_SLOTS] = {0, 0, 0};
    TEST_ASSERT_FALSE(isOrderComplete(50, 50, stillCooking));
    TEST_ASSERT_FALSE(isOrderComplete(50, 50, lastAtStation3));
    TEST_ASSERT_TRUE(isOrderComplete(50, 50, empty));
    TEST_ASSERT_FALSE(isOrderComplete(49, 50, empty));
    TEST_ASSERT_FALSE(isOrderComplete(0, 0, empty));
}

static void test_in_flight_count() {
    using namespace order_progress;
    const int none[QUEUE_SLOTS] = {0, 0, 0};
    const int two[QUEUE_SLOTS] = {1, 0, 1};
    const int three[QUEUE_SLOTS] = {1, 1, 1};
    TEST_ASSERT_EQUAL_INT(0, inFlightCount(none));
    TEST_ASSERT_EQUAL_INT(2, inFlightCount(two));
    TEST_ASSERT_EQUAL_INT(3, inFlightCount(three));
}

static void test_queue_clear_uncounts_in_flight_hoppers() {
    using namespace order_progress;
    const int one[QUEUE_SLOTS] = {1, 0, 0};
    const int two[QUEUE_SLOTS] = {0, 1, 1};
    const int three[QUEUE_SLOTS] = {1, 1, 1};
    const int none[QUEUE_SLOTS] = {0, 0, 0};
    TEST_ASSERT_EQUAL_INT(9, countAfterQueueClear(10, one));
    TEST_ASSERT_EQUAL_INT(8, countAfterQueueClear(10, two));
    TEST_ASSERT_EQUAL_INT(47, countAfterQueueClear(50, three));
    TEST_ASSERT_EQUAL_INT(10, countAfterQueueClear(10, none));
    TEST_ASSERT_EQUAL_INT(0, countAfterQueueClear(2, three));
}

static void test_progress_holds_at_99_until_last_hopper_removed() {
    using namespace order_progress;
    const int stillCooking[QUEUE_SLOTS] = {0, 1, 1};
    const int lastAtStation3[QUEUE_SLOTS] = {0, 0, 1};
    const int empty[QUEUE_SLOTS] = {0, 0, 0};
    TEST_ASSERT_EQUAL_INT(99, progressPercent(15, 15, stillCooking));
    TEST_ASSERT_EQUAL_INT(99, progressPercent(15, 15, lastAtStation3));
    TEST_ASSERT_EQUAL_INT(100, progressPercent(15, 15, empty));
    TEST_ASSERT_EQUAL_INT(93, progressPercent(14, 15, stillCooking));
    TEST_ASSERT_EQUAL_INT(0, progressPercent(0, 15, empty));
    TEST_ASSERT_EQUAL_INT(0, progressPercent(3, 0, empty));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_accepted_pours_count_up_to_target);
    RUN_TEST(test_pouring_stops_at_target);
    RUN_TEST(test_order_completes_only_when_queue_is_empty);
    RUN_TEST(test_in_flight_count);
    RUN_TEST(test_queue_clear_uncounts_in_flight_hoppers);
    RUN_TEST(test_progress_holds_at_99_until_last_hopper_removed);
    return UNITY_END();
}
