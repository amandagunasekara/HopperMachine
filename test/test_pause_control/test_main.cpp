#include <unity.h>
#include "pause_control.h"

static void test_held_down_coalesces_into_one_pause_request() {
    bool pausePending = false;
    bool paused = false;
    unsigned int acceptedRequests = 0;

    for (unsigned int sample = 0; sample < 5; ++sample) {
        if (pause_control::shouldRequestPause(pausePending, paused)) {
            pausePending = true;
            ++acceptedRequests;
        }
    }

    TEST_ASSERT_EQUAL_UINT(1, acceptedRequests);
    TEST_ASSERT_TRUE(pausePending);
}

static void test_up_during_pause_pending_is_resume() {
    TEST_ASSERT_TRUE(pause_control::shouldRequestResume(true, false, false));
}

static void test_up_while_paused_is_resume() {
    TEST_ASSERT_TRUE(pause_control::shouldRequestResume(false, true, false));
}

static void test_up_while_idle_is_not_resume() {
    TEST_ASSERT_FALSE(pause_control::shouldRequestResume(false, false, false));
}

static void test_direction_gesture_does_not_repeat_until_neutral() {
    int8_t lastDirection = 0;
    TEST_ASSERT_TRUE(pause_control::isNewDirectionGesture(1, lastDirection));
    lastDirection = 1;
    TEST_ASSERT_FALSE(pause_control::isNewDirectionGesture(1, lastDirection));
    lastDirection = 0;
    TEST_ASSERT_TRUE(pause_control::isNewDirectionGesture(1, lastDirection));
}

static void test_horizontal_right_uses_calibrated_inverted_x_direction() {
    TEST_ASSERT_EQUAL_INT8(-1, pause_control::analogDirection(900, 1900, 500));
    TEST_ASSERT_EQUAL_INT8(0, pause_control::analogDirection(1900, 1900, 500));
    TEST_ASSERT_EQUAL_INT8(1, pause_control::analogDirection(2900, 1900, 500));
}

static void test_horizontal_gesture_is_independent_of_vertical_direction() {
    int8_t previousX = 0;
    int8_t previousY = 0;
    const int8_t xDirection = pause_control::analogDirection(900, 1900, 500);
    int8_t yDirection = pause_control::analogDirection(2900, 1900, 500);

    TEST_ASSERT_TRUE(pause_control::isNewDirectionGesture(xDirection, previousX));
    previousX = xDirection;
    TEST_ASSERT_TRUE(pause_control::isNewDirectionGesture(yDirection, previousY));
    previousY = yDirection;

    yDirection = pause_control::analogDirection(900, 1900, 500);
    TEST_ASSERT_FALSE(pause_control::isNewDirectionGesture(xDirection, previousX));
    TEST_ASSERT_TRUE(pause_control::isNewDirectionGesture(yDirection, previousY));
}

static void test_remaining_phase_time_subtracts_only_active_elapsed_time() {
    TEST_ASSERT_EQUAL_UINT32(750, pause_control::remainingAfterElapsed(1000, 250));
    TEST_ASSERT_EQUAL_UINT32(0, pause_control::remainingAfterElapsed(1000, 1000));
    TEST_ASSERT_EQUAL_UINT32(0, pause_control::remainingAfterElapsed(1000, 1200));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_held_down_coalesces_into_one_pause_request);
    RUN_TEST(test_up_during_pause_pending_is_resume);
    RUN_TEST(test_up_while_paused_is_resume);
    RUN_TEST(test_up_while_idle_is_not_resume);
    RUN_TEST(test_direction_gesture_does_not_repeat_until_neutral);
    RUN_TEST(test_horizontal_right_uses_calibrated_inverted_x_direction);
    RUN_TEST(test_horizontal_gesture_is_independent_of_vertical_direction);
    RUN_TEST(test_remaining_phase_time_subtracts_only_active_elapsed_time);
    return UNITY_END();
}
