#include <unity.h>
#include "preheat_control.h"

static void test_preheat_target_is_five_below_production_minimum() {
    TEST_ASSERT_EQUAL_FLOAT(MIN_PAN_TEMP_C - 5.0f, preheat_control::TARGET_TEMP_C);
    TEST_ASSERT_EQUAL_FLOAT(130.0f, preheat_control::REMINDER_TEMP_C);
}

static void test_preheat_requires_all_pans_to_reach_target() {
    const float t = preheat_control::TARGET_TEMP_C;
    const float panTemps[4] = {t, t + 1.0f, 145.1f, t};
    const bool allKnown[4] = {true, true, true, true};
    const bool missingPan[4] = {true, true, true, false};
    const float coldPan[4] = {t, t + 1.0f, 145.1f, t - 0.1f};
    const float spec128[4] = {MIN_PAN_TEMP_C, 140.0f, MIN_PAN_TEMP_C - 7.0f, 150.0f};
    const float spec132[4] = {MIN_PAN_TEMP_C, 140.0f, MIN_PAN_TEMP_C - 3.0f, 150.0f};

    TEST_ASSERT_TRUE(preheat_control::allPansAtTarget(panTemps, allKnown));
    TEST_ASSERT_FALSE(preheat_control::allPansAtTarget(panTemps, missingPan));
    TEST_ASSERT_FALSE(preheat_control::allPansAtTarget(coldPan, allKnown));
    TEST_ASSERT_FALSE(preheat_control::allPansAtTarget(spec128, allKnown));
    TEST_ASSERT_TRUE(preheat_control::allPansAtTarget(spec132, allKnown));
}

static void test_any_known_cold_pan_is_routed() {
    const float t = preheat_control::TARGET_TEMP_C;
    const float twoHotTwoCold[4] = {146.0f, 150.0f, t - 1.0f, 120.0f};
    const float oneCold[4] = {146.0f, t, t - 1.0f, 150.0f};
    const float twoCold[4] = {t, t, t - 1.0f, 120.0f};
    const float allAtTarget[4] = {t, t + 5.0f, 145.1f, 150.0f};
    const float missingPan[4] = {146.0f, 150.0f, t, 0.0f};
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

static void test_unmeasured_pans_get_cold_hold() {
    using namespace preheat_control;
    const float noReadings[4] = {};
    const bool noneKnown[4] = {};
    const float hotButOneUnknown[4] = {140.0f, 140.0f, 140.0f, 0.0f};
    const bool oneUnknown[4] = {true, true, true, false};
    assertStage(DwellStage::COLD, selectDwellStage(noReadings, noneKnown));
    assertStage(DwellStage::COLD, selectDwellStage(hotButOneUnknown, oneUnknown));
    TEST_ASSERT_EQUAL_UINT32(8000, stationDwellMs(noReadings, noneKnown));
}

static void test_any_pan_below_80_gets_eight_seconds() {
    using namespace preheat_control;
    const float panTemps[4] = {140.0f, 79.9f, 135.0f, 120.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::COLD, selectDwellStage(panTemps, allKnown));
    TEST_ASSERT_EQUAL_UINT32(COLD_DWELL_MS, stationDwellMs(panTemps, allKnown));
    TEST_ASSERT_EQUAL_UINT32(8000, COLD_DWELL_MS);
}

static void test_all_pans_80_to_115_get_five_seconds() {
    using namespace preheat_control;
    const float atLowerEdge[4] = {80.0f, 120.0f, 130.0f, 140.0f};
    const float justBelow115[4] = {114.9f, 120.0f, 130.0f, 140.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::WARM, selectDwellStage(atLowerEdge, allKnown));
    assertStage(DwellStage::WARM, selectDwellStage(justBelow115, allKnown));
    TEST_ASSERT_EQUAL_UINT32(5000, stationDwellMs(justBelow115, allKnown));
    TEST_ASSERT_EQUAL_UINT32(5000, WARM_DWELL_MS);
}

static void test_all_pans_115_or_above_get_three_seconds() {
    using namespace preheat_control;
    const float atEdge[4] = {115.0f, 129.9f, 150.0f, 160.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::HOT, selectDwellStage(atEdge, allKnown));
    TEST_ASSERT_EQUAL_UINT32(3000, stationDwellMs(atEdge, allKnown));
    TEST_ASSERT_EQUAL_UINT32(3000, HOT_DWELL_MS);
}

static void test_hold_lengthens_when_coldest_pan_cools() {
    using namespace preheat_control;
    float panTemps[4] = {120.0f, 125.0f, 130.0f, 135.0f};
    const bool allKnown[4] = {true, true, true, true};
    assertStage(DwellStage::HOT, selectDwellStage(panTemps, allKnown));
    panTemps[2] = 100.0f;
    assertStage(DwellStage::WARM, selectDwellStage(panTemps, allKnown));
    panTemps[2] = 57.3f;
    assertStage(DwellStage::COLD, selectDwellStage(panTemps, allKnown));
}

static void test_coldest_reading_reports_minimum_and_completeness() {
    using namespace preheat_control;
    const float panTemps[4] = {143.0f, 144.0f, 57.3f, 87.2f};
    const bool allKnown[4] = {true, true, true, true};
    const bool oneUnknown[4] = {true, false, true, true};
    float coldestC = 0.0f;
    TEST_ASSERT_TRUE(coldestReading(panTemps, allKnown, coldestC));
    TEST_ASSERT_EQUAL_FLOAT(57.3f, coldestC);
    TEST_ASSERT_FALSE(coldestReading(panTemps, oneUnknown, coldestC));
}

static void test_preheat_cooling_limit_is_140() {
    TEST_ASSERT_EQUAL_FLOAT(140.0f, preheat_control::PREHEAT_COOL_TEMP_C);
}

static void test_dwell_stage_names_are_distinct() {
    using namespace preheat_control;
    TEST_ASSERT_EQUAL_STRING("cold", dwellStageName(DwellStage::COLD));
    TEST_ASSERT_EQUAL_STRING("warm", dwellStageName(DwellStage::WARM));
    TEST_ASSERT_EQUAL_STRING("hot", dwellStageName(DwellStage::HOT));
}

static void test_default_hold_mode_is_adaptive() {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(preheat_control::HoldMode::ADAPTIVE),
                          static_cast<int>(preheat_control::HOLD_MODE));
}

static void test_stops_until_station_one_for_every_station() {
    using namespace preheat_control;
    // P1 at Station 1: P0 at Station 2, P3 at Station 3, P2 at Station 4.
    TEST_ASSERT_EQUAL_UINT8(0, stopsUntilStationOne(1, 1));
    TEST_ASSERT_EQUAL_UINT8(3, stopsUntilStationOne(0, 1));
    TEST_ASSERT_EQUAL_UINT8(2, stopsUntilStationOne(3, 1));
    TEST_ASSERT_EQUAL_UINT8(1, stopsUntilStationOne(2, 1));
}

static void test_learned_rate_from_two_readings() {
    using namespace preheat_control;
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.6f, learnedRate(100.0f, 0, 118.0f, 30000));
    TEST_ASSERT_EQUAL_FLOAT(DEFAULT_RATE_CPS, learnedRate(120.0f, 0, 118.0f, 30000));
    TEST_ASSERT_EQUAL_FLOAT(DEFAULT_RATE_CPS, learnedRate(120.0f, 0, 120.0f, 30000));
    TEST_ASSERT_EQUAL_FLOAT(DEFAULT_RATE_CPS, learnedRate(100.0f, 1000, 110.0f, 1999));
    TEST_ASSERT_EQUAL_FLOAT(DEFAULT_RATE_CPS, learnedRate(100.0f, 5000, 110.0f, 4000));
    TEST_ASSERT_EQUAL_FLOAT(MAX_RATE_CPS, learnedRate(100.0f, 0, 200.0f, 10000));
}

// Pan P1 at Station 1; P0 at S2 (3 stops), P3 at S3 (2 stops), P2 at S4 (1 stop).
// Temperatures are given relative to TARGET_TEMP_C.
static uint32_t holdFor(float p0, float p1, float p2, float p3, bool allKnown = true) {
    using namespace preheat_control;
    const float t = TARGET_TEMP_C;
    const float temps[4] = {t + p0, t + p1, t + p2, t + p3};
    const bool known[4] = {true, true, true, allKnown};
    const uint32_t readAt[4] = {10000, 10000, 10000, 10000};
    const float rates[4] = {0.6f, 0.6f, 0.6f, 0.6f};
    return adaptiveHoldMs(temps, known, readAt, rates, 1, 10000, DEFAULT_MOVE_MS);
}

static void test_adaptive_survey_lap_uses_measure_hold() {
    TEST_ASSERT_EQUAL_UINT32(preheat_control::MEASURE_DWELL_MS,
                             holdFor(10.0f, 10.0f, 10.0f, -130.0f, false));
}

static void test_adaptive_all_hot_uses_measure_hold() {
    TEST_ASSERT_EQUAL_UINT32(preheat_control::MEASURE_DWELL_MS,
                             holdFor(10.0f, 1.0f, 20.0f, 0.0f));
}

static void test_adaptive_no_extra_for_cold_pan_at_station_one() {
    TEST_ASSERT_EQUAL_UINT32(preheat_control::MEASURE_DWELL_MS,
                             holdFor(10.0f, -1.0f, 20.0f, 10.0f));
}

static void test_adaptive_no_extra_when_pan_needs_another_lap() {
    TEST_ASSERT_EQUAL_UINT32(preheat_control::MEASURE_DWELL_MS,
                             holdFor(10.0f, 10.0f, 20.0f, -50.0f));
}

static void test_adaptive_no_extra_when_pan_will_be_hot_anyway() {
    // P3 at S3: +7.64 C by its next reading at minimum holds -> target + 6.6 C.
    TEST_ASSERT_EQUAL_UINT32(preheat_control::MEASURE_DWELL_MS,
                             holdFor(10.0f, 10.0f, 20.0f, -1.0f));
}

static void test_adaptive_extends_hold_to_finish_this_lap() {
    // P3 at S3 reaches target + 0.8 C at its next reading; 1.2 C more needs 2 s at 0.6 C/s.
    TEST_ASSERT_UINT32_WITHIN(2, 3000, holdFor(10.0f, 10.0f, 20.0f, -6.844f));
}

static void test_adaptive_reports_deciding_pan() {
    using namespace preheat_control;
    const float t = TARGET_TEMP_C;
    const float temps[4] = {t + 10.0f, t + 10.0f, t + 20.0f, t - 6.844f};
    const bool known[4] = {true, true, true, true};
    const uint32_t readAt[4] = {10000, 10000, 10000, 10000};
    const float rates[4] = {0.6f, 0.6f, 0.6f, 0.6f};
    int deciding = 99;
    adaptiveHoldMs(temps, known, readAt, rates, 1, 10000, DEFAULT_MOVE_MS, &deciding);
    TEST_ASSERT_EQUAL_INT(3, deciding);
    const float allHot[4] = {t + 10.0f, t + 10.0f, t + 20.0f, t + 10.0f};
    adaptiveHoldMs(allHot, known, readAt, rates, 1, 10000, DEFAULT_MOVE_MS, &deciding);
    TEST_ASSERT_EQUAL_INT(-1, deciding);
}

static void test_adaptive_extension_is_capped_at_eight_seconds() {
    // P0 at S2 needs 10 s extra (fits in its 3 stops) -> this stop holds the 8 s maximum.
    TEST_ASSERT_EQUAL_UINT32(preheat_control::MAX_ADAPTIVE_HOLD_MS,
                             holdFor(-15.166f, 10.0f, 20.0f, 10.0f));
}

static void test_hold_complete_waits_for_settled_reading() {
    using preheat_control::holdComplete;
    TEST_ASSERT_FALSE(holdComplete(999, 1000, true));
    TEST_ASSERT_TRUE(holdComplete(1000, 1000, true));
    TEST_ASSERT_FALSE(holdComplete(1000, 1000, false));
    TEST_ASSERT_FALSE(holdComplete(2999, 1000, false));
    TEST_ASSERT_TRUE(holdComplete(3000, 1000, false));
    TEST_ASSERT_FALSE(holdComplete(7999, 8000, true));
    TEST_ASSERT_TRUE(holdComplete(8000, 8000, false));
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
    RUN_TEST(test_preheat_target_is_five_below_production_minimum);
    RUN_TEST(test_preheat_requires_all_pans_to_reach_target);
    RUN_TEST(test_any_known_cold_pan_is_routed);
    RUN_TEST(test_cold_pan_route_visits_both_burners_before_station_one);
    RUN_TEST(test_third_burner_reminder_requires_three_pans_above_130);
    RUN_TEST(test_third_burner_reminder_requires_strictly_above_130);
    RUN_TEST(test_unmeasured_pans_get_cold_hold);
    RUN_TEST(test_any_pan_below_80_gets_eight_seconds);
    RUN_TEST(test_all_pans_80_to_115_get_five_seconds);
    RUN_TEST(test_all_pans_115_or_above_get_three_seconds);
    RUN_TEST(test_hold_lengthens_when_coldest_pan_cools);
    RUN_TEST(test_coldest_reading_reports_minimum_and_completeness);
    RUN_TEST(test_preheat_cooling_limit_is_140);
    RUN_TEST(test_dwell_stage_names_are_distinct);
    RUN_TEST(test_default_hold_mode_is_adaptive);
    RUN_TEST(test_stops_until_station_one_for_every_station);
    RUN_TEST(test_learned_rate_from_two_readings);
    RUN_TEST(test_adaptive_survey_lap_uses_measure_hold);
    RUN_TEST(test_adaptive_all_hot_uses_measure_hold);
    RUN_TEST(test_adaptive_no_extra_for_cold_pan_at_station_one);
    RUN_TEST(test_adaptive_no_extra_when_pan_needs_another_lap);
    RUN_TEST(test_adaptive_no_extra_when_pan_will_be_hot_anyway);
    RUN_TEST(test_adaptive_extends_hold_to_finish_this_lap);
    RUN_TEST(test_adaptive_reports_deciding_pan);
    RUN_TEST(test_adaptive_extension_is_capped_at_eight_seconds);
    RUN_TEST(test_hold_complete_waits_for_settled_reading);
    RUN_TEST(test_pan_after_notches_wraps_around_four_pans);
    RUN_TEST(test_advance_route_matches_repeated_next_route_station);
    RUN_TEST(test_fresh_notch_requires_clear_then_stationary_debounce_when_starting_active);
    RUN_TEST(test_fresh_notch_requires_clear_then_stationary_debounce_when_starting_inactive);
    RUN_TEST(test_unstable_notch_is_rejected_before_validation);
    return UNITY_END();
}
