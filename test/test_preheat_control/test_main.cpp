#include <unity.h>
#include "preheat_control.h"

static void test_preheat_requires_all_pans_to_reach_target() {
    const float panTemps[4] = {130.0f, 131.0f, 145.1f, 130.0f};
    const bool allKnown[4] = {true, true, true, true};
    const bool missingPan[4] = {true, true, true, false};
    const float coldPan[4] = {130.0f, 131.0f, 145.1f, 129.9f};

    TEST_ASSERT_TRUE(preheat_control::allPansAtTarget(panTemps, allKnown));
    TEST_ASSERT_FALSE(preheat_control::allPansAtTarget(panTemps, missingPan));
    TEST_ASSERT_FALSE(preheat_control::allPansAtTarget(coldPan, allKnown));
}

static void test_any_known_cold_pan_is_routed() {
    const float twoHotTwoCold[4] = {146.0f, 150.0f, 129.0f, 120.0f};
    const float oneCold[4] = {146.0f, 130.0f, 129.0f, 150.0f};
    const float twoCold[4] = {130.0f, 130.0f, 129.0f, 120.0f};
    const float allAtTarget[4] = {130.0f, 135.0f, 145.1f, 150.0f};
    const float missingPan[4] = {146.0f, 150.0f, 130.0f, 0.0f};
    const bool oneColdKnown[4] = {true, true, true, false};
    const bool oneMissing[4] = {true, true, true, false};
    const bool allKnown[4] = {true, true, true, true};

    TEST_ASSERT_TRUE(preheat_control::hasColdPan(twoHotTwoCold, allKnown));
    TEST_ASSERT_TRUE(preheat_control::hasColdPan(oneCold, oneColdKnown));
    TEST_ASSERT_TRUE(preheat_control::hasColdPan(twoCold, allKnown));
    TEST_ASSERT_FALSE(preheat_control::hasColdPan(allAtTarget, allKnown));
    TEST_ASSERT_FALSE(preheat_control::hasColdPan(missingPan, oneMissing));
}

static void test_cold_pan_route_visits_both_burners_before_station_one() {
    using namespace preheat_control;
    TEST_ASSERT_EQUAL_UINT8(STATION_2, nextRouteStation(STATION_1));
    TEST_ASSERT_EQUAL_UINT8(STATION_3, nextRouteStation(STATION_2));
    TEST_ASSERT_EQUAL_UINT8(STATION_4, nextRouteStation(STATION_3));
    TEST_ASSERT_EQUAL_UINT8(STATION_1, nextRouteStation(STATION_4));
    TEST_ASSERT_EQUAL_UINT8(NO_STATION, nextRouteStation(NO_STATION));
}

static void test_third_burner_reminder_requires_three_pans_above_130() {
    const float threeAbove[4] = {130.1f, 131.0f, 145.1f, 130.0f};
    const float twoAbove[4] = {130.1f, 131.0f, 129.9f, 130.0f};
    const bool allKnown[4] = {true, true, true, true};
    TEST_ASSERT_TRUE(preheat_control::shouldRemindTurnOffThirdBurner(
        threeAbove, allKnown));
    TEST_ASSERT_FALSE(preheat_control::shouldRemindTurnOffThirdBurner(
        twoAbove, allKnown));
}

static void test_third_burner_reminder_requires_strictly_above_130() {
    const float panTemps[4] = {130.0f, 130.0f, 130.0f, 150.0f};
    const bool allKnown[4] = {true, true, true, true};
    TEST_ASSERT_FALSE(preheat_control::shouldRemindTurnOffThirdBurner(
        panTemps, allKnown));
}

static void assertStage(preheat_control::DwellStage expected,
                        preheat_control::DwellStage actual) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual));
}

static void test_first_cycle_dwell_is_eight_seconds_regardless_of_temperature() {
    using namespace preheat_control;
    const float hot[4] = {140.0f, 140.0f, 140.0f, 140.0f};
    const bool allKnown[4] = {true, true, true, true};
    const float cold[4] = {};
    const bool noneKnown[4] = {};
    for (uint32_t index = 0; index < PAN_COUNT; ++index) {
        TEST_ASSERT_EQUAL_UINT32(FIRST_CYCLE_DWELL_MS, stationDwellMs(index, hot, allKnown, 0));
        TEST_ASSERT_EQUAL_UINT32(FIRST_CYCLE_DWELL_MS, stationDwellMs(index, cold, noneKnown, 0));
    }
    TEST_ASSERT_EQUAL_UINT32(8000, FIRST_CYCLE_DWELL_MS);
}

static void test_first_cycle_overrides_cold_pan_at_burner() {
    using namespace preheat_control;
    const float cold[4] = {50.0f, 50.0f, 50.0f, 50.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::FIRST_CYCLE, selectDwellStage(2, cold, allKnown, 2));
}

static void test_later_dwell_is_five_seconds_with_unknown_pan() {
    using namespace preheat_control;
    // P2 at Station 1 is unknown; burner pans P1 and P0 are at target.
    const float panTemps[4] = {135.0f, 135.0f, 0.0f, 120.0f};
    const bool oneUnknown[4] = {true, true, false, true};
    assertStage(DwellStage::STANDARD, selectDwellStage(4, panTemps, oneUnknown, 2));
    TEST_ASSERT_EQUAL_UINT32(STANDARD_DWELL_MS, stationDwellMs(4, panTemps, oneUnknown, 2));
    TEST_ASSERT_EQUAL_UINT32(5000, STANDARD_DWELL_MS);
}

static void test_later_dwell_is_five_seconds_with_pan_at_exactly_100() {
    using namespace preheat_control;
    // P1 at Station 1 reads exactly 100C; burner pans P0 and P3 are at target.
    const float panTemps[4] = {135.0f, 100.0f, 120.0f, 135.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::STANDARD, selectDwellStage(4, panTemps, allKnown, 1));
}

static void test_later_dwell_is_three_seconds_when_all_pans_above_100() {
    using namespace preheat_control;
    // P0 at Station 1 is below target; burner pans P3 and P2 are at target.
    const float panTemps[4] = {100.1f, 110.0f, 146.0f, 135.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::HOT, selectDwellStage(4, panTemps, allKnown, 0));
    TEST_ASSERT_EQUAL_UINT32(HOT_DWELL_MS, stationDwellMs(25, panTemps, allKnown, 0));
    TEST_ASSERT_EQUAL_UINT32(3000, HOT_DWELL_MS);
}

static void test_hot_dwell_falls_back_to_five_seconds_when_pan_cools() {
    using namespace preheat_control;
    // P0 at Station 1 below target, P1 passing Station 4, burner pans at target.
    float panTemps[4] = {110.0f, 110.0f, 135.0f, 135.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::HOT, selectDwellStage(8, panTemps, allKnown, 0));
    panTemps[1] = 99.5f;
    assertStage(DwellStage::STANDARD, selectDwellStage(9, panTemps, allKnown, 0));
    panTemps[1] = 101.0f;
    assertStage(DwellStage::HOT, selectDwellStage(10, panTemps, allKnown, 0));
}

static void test_pan_at_station_wraps_around() {
    using namespace preheat_control;
    TEST_ASSERT_EQUAL_UINT8(0, panAtStation(0, STATION_1));
    TEST_ASSERT_EQUAL_UINT8(3, panAtStation(0, STATION_2));
    TEST_ASSERT_EQUAL_UINT8(2, panAtStation(0, STATION_3));
    TEST_ASSERT_EQUAL_UINT8(1, panAtStation(0, STATION_4));
    TEST_ASSERT_EQUAL_UINT8(0, panAtStation(1, STATION_2));
    TEST_ASSERT_EQUAL_UINT8(3, panAtStation(1, STATION_3));
    TEST_ASSERT_EQUAL_UINT8(2, panAtStation(3, STATION_2));
}

static void test_cold_pan_at_either_burner_gets_burner_priority() {
    using namespace preheat_control;
    const bool allKnown[4] = {true, true, true, true};
    // P0 at Station 1: Station 2 holds P3, Station 3 holds P2. All pans > 100C.
    const float coldAtStation2[4] = {135.0f, 140.0f, 140.0f, 110.0f};
    const float coldAtStation3[4] = {135.0f, 140.0f, 110.0f, 140.0f};
    assertStage(DwellStage::BURNER_PRIORITY, selectDwellStage(6, coldAtStation2, allKnown, 0));
    assertStage(DwellStage::BURNER_PRIORITY, selectDwellStage(6, coldAtStation3, allKnown, 0));
    TEST_ASSERT_EQUAL_UINT32(5000, stationDwellMs(6, coldAtStation2, allKnown, 0));
}

static void test_burner_priority_beats_pass_through() {
    using namespace preheat_control;
    const float panTemps[4] = {140.0f, 140.0f, 140.0f, 120.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::BURNER_PRIORITY, selectDwellStage(5, panTemps, allKnown, 0));
}

static void test_pass_through_when_station_one_pan_is_at_target() {
    using namespace preheat_control;
    const float panTemps[4] = {130.0f, 95.0f, 140.0f, 140.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::PASS_THROUGH, selectDwellStage(5, panTemps, allKnown, 0));
    TEST_ASSERT_EQUAL_UINT32(1500, stationDwellMs(5, panTemps, allKnown, 0));
}

static void test_station_one_just_below_target_uses_temperature_rule() {
    using namespace preheat_control;
    float panTemps[4] = {129.9f, 140.0f, 140.0f, 140.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::HOT, selectDwellStage(5, panTemps, allKnown, 0));
    panTemps[1] = 95.0f;  // P1 is passing Station 4
    assertStage(DwellStage::STANDARD, selectDwellStage(5, panTemps, allKnown, 0));
}

static void test_unknown_pan_at_burner_does_not_trigger_burner_priority() {
    using namespace preheat_control;
    const float panTemps[4] = {140.0f, 140.0f, 140.0f, 0.0f};
    const bool p3Unknown[4] = {true, true, true, false};
    assertStage(DwellStage::PASS_THROUGH, selectDwellStage(5, panTemps, p3Unknown, 0));
}

static void test_order_78_replay_prioritizes_last_cold_pan() {
    using namespace preheat_control;
    const bool allKnown[4] = {true, true, true, true};
    // Latest readings at the start of order #78 index 16; P3 is the last cold pan.
    float panTemps[4] = {127.0f, 132.7f, 135.7f, 128.9f};
    assertStage(DwellStage::BURNER_PRIORITY, selectDwellStage(16, panTemps, allKnown, 0));
    panTemps[0] = 138.6f;
    assertStage(DwellStage::BURNER_PRIORITY, selectDwellStage(17, panTemps, allKnown, 1));
    panTemps[1] = 135.2f;
    assertStage(DwellStage::PASS_THROUGH, selectDwellStage(18, panTemps, allKnown, 2));
}

static void test_dwell_stage_names_are_distinct() {
    using namespace preheat_control;
    TEST_ASSERT_EQUAL_STRING("burner-priority", dwellStageName(DwellStage::BURNER_PRIORITY));
    TEST_ASSERT_EQUAL_STRING("pass-through", dwellStageName(DwellStage::PASS_THROUGH));
    TEST_ASSERT_EQUAL_STRING("standard", dwellStageName(DwellStage::STANDARD));
}

static void test_pan_after_notches_wraps_around_four_pans() {
    using namespace preheat_control;
    TEST_ASSERT_EQUAL_UINT8(2, panAfterNotches(2, 0));
    TEST_ASSERT_EQUAL_UINT8(3, panAfterNotches(2, 1));
    TEST_ASSERT_EQUAL_UINT8(0, panAfterNotches(3, 1));
    TEST_ASSERT_EQUAL_UINT8(1, panAfterNotches(1, 4));
    TEST_ASSERT_EQUAL_UINT8(2, panAfterNotches(1, 4001));
    TEST_ASSERT_EQUAL_UINT8(0, panAfterNotches(1, 0xFFFFFFFFu));
}

static void test_advance_route_matches_repeated_next_route_station() {
    using namespace preheat_control;
    TEST_ASSERT_EQUAL_UINT8(STATION_1, advanceRoute(STATION_1, 0));
    TEST_ASSERT_EQUAL_UINT8(STATION_3, advanceRoute(STATION_1, 2));
    TEST_ASSERT_EQUAL_UINT8(STATION_1, advanceRoute(STATION_2, 3));
    TEST_ASSERT_EQUAL_UINT8(STATION_4, advanceRoute(STATION_4, 8));
    TEST_ASSERT_EQUAL_UINT8(STATION_2, advanceRoute(STATION_3, 4003));
    TEST_ASSERT_EQUAL_UINT8(NO_STATION, advanceRoute(NO_STATION, 5));
}

static void test_fresh_notch_requires_clear_then_stationary_debounce_when_starting_active() {
    using preheat_control::FreshNotchAction;
    preheat_control::FreshNotchValidator validator;

    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::WAITING),
                      static_cast<int>(validator.observe(true, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::WAITING),
                      static_cast<int>(validator.observe(false, 10)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::CLEAR_CONFIRMED),
                      static_cast<int>(validator.observe(false, 60)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::STOP_AT_NOTCH),
                      static_cast<int>(validator.observe(true, 70)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::WAITING),
                      static_cast<int>(validator.observe(true, 119)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::VALIDATED),
                      static_cast<int>(validator.observe(true, 120)));
}

static void test_fresh_notch_requires_clear_then_stationary_debounce_when_starting_inactive() {
    using preheat_control::FreshNotchAction;
    preheat_control::FreshNotchValidator validator;

    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::WAITING),
                      static_cast<int>(validator.observe(false, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::CLEAR_CONFIRMED),
                      static_cast<int>(validator.observe(false, 50)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::STOP_AT_NOTCH),
                      static_cast<int>(validator.observe(true, 60)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::VALIDATED),
                      static_cast<int>(validator.observe(true, 110)));
}

static void test_unstable_notch_is_rejected_before_validation() {
    using preheat_control::FreshNotchAction;
    preheat_control::FreshNotchValidator validator;

    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::WAITING),
                      static_cast<int>(validator.observe(false, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::CLEAR_CONFIRMED),
                      static_cast<int>(validator.observe(false, 50)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::STOP_AT_NOTCH),
                      static_cast<int>(validator.observe(true, 60)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::WAITING),
                      static_cast<int>(validator.observe(true, 80)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::REJECTED),
                      static_cast<int>(validator.observe(false, 85)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::WAITING),
                      static_cast<int>(validator.observe(false, 134)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::CLEAR_CONFIRMED),
                      static_cast<int>(validator.observe(false, 135)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::STOP_AT_NOTCH),
                      static_cast<int>(validator.observe(true, 140)));
    TEST_ASSERT_EQUAL(static_cast<int>(FreshNotchAction::VALIDATED),
                      static_cast<int>(validator.observe(true, 190)));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_preheat_requires_all_pans_to_reach_target);
    RUN_TEST(test_any_known_cold_pan_is_routed);
    RUN_TEST(test_cold_pan_route_visits_both_burners_before_station_one);
    RUN_TEST(test_third_burner_reminder_requires_three_pans_above_130);
    RUN_TEST(test_third_burner_reminder_requires_strictly_above_130);
    RUN_TEST(test_first_cycle_dwell_is_eight_seconds_regardless_of_temperature);
    RUN_TEST(test_later_dwell_is_five_seconds_with_unknown_pan);
    RUN_TEST(test_later_dwell_is_five_seconds_with_pan_at_exactly_100);
    RUN_TEST(test_later_dwell_is_three_seconds_when_all_pans_above_100);
    RUN_TEST(test_hot_dwell_falls_back_to_five_seconds_when_pan_cools);
    RUN_TEST(test_first_cycle_overrides_cold_pan_at_burner);
    RUN_TEST(test_pan_at_station_wraps_around);
    RUN_TEST(test_cold_pan_at_either_burner_gets_burner_priority);
    RUN_TEST(test_burner_priority_beats_pass_through);
    RUN_TEST(test_pass_through_when_station_one_pan_is_at_target);
    RUN_TEST(test_station_one_just_below_target_uses_temperature_rule);
    RUN_TEST(test_unknown_pan_at_burner_does_not_trigger_burner_priority);
    RUN_TEST(test_order_78_replay_prioritizes_last_cold_pan);
    RUN_TEST(test_dwell_stage_names_are_distinct);
    RUN_TEST(test_pan_after_notches_wraps_around_four_pans);
    RUN_TEST(test_advance_route_matches_repeated_next_route_station);
    RUN_TEST(test_fresh_notch_requires_clear_then_stationary_debounce_when_starting_active);
    RUN_TEST(test_fresh_notch_requires_clear_then_stationary_debounce_when_starting_inactive);
    RUN_TEST(test_unstable_notch_is_rejected_before_validation);
    return UNITY_END();
}
