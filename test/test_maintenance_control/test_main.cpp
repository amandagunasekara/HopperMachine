#include <unity.h>
#include "maintenance_control.h"

using maintenance_control::FreshSpreadSeek;
using maintenance_control::MaintenanceSetupGate;
using maintenance_control::SpreadReference;
using maintenance_control::SpreadSeekResult;

static void test_fresh_seek_requires_new_edge_when_sensor_starts_inactive() {
    FreshSpreadSeek seek(false, 100);
    TEST_ASSERT_EQUAL(static_cast<int>(SpreadSeekResult::SEARCHING),
                      static_cast<int>(seek.observe(false, 10)));
    TEST_ASSERT_EQUAL(static_cast<int>(SpreadSeekResult::FOUND),
                      static_cast<int>(seek.observe(true, 20)));
}

static void test_fresh_seek_clears_initial_active_level_before_new_edge() {
    FreshSpreadSeek seek(true, 100);
    TEST_ASSERT_EQUAL(static_cast<int>(SpreadSeekResult::SEARCHING),
                      static_cast<int>(seek.observe(true, 10)));
    TEST_ASSERT_EQUAL(static_cast<int>(SpreadSeekResult::SEARCHING),
                      static_cast<int>(seek.observe(false, 20)));
    TEST_ASSERT_EQUAL(static_cast<int>(SpreadSeekResult::FOUND),
                      static_cast<int>(seek.observe(true, 30)));
}

static void test_fresh_seek_fails_at_one_revolution_without_edge() {
    FreshSpreadSeek seek(false, 100);
    TEST_ASSERT_EQUAL(static_cast<int>(SpreadSeekResult::FAILED),
                      static_cast<int>(seek.observe(false, 100)));
}

static void test_fresh_seek_fails_when_interrupted() {
    FreshSpreadSeek seek(false, 100);
    TEST_ASSERT_EQUAL(static_cast<int>(SpreadSeekResult::FAILED),
                      static_cast<int>(seek.observe(false, 10, true)));
}

static void test_spread_reference_is_invalid_until_established() {
    SpreadReference reference;
    TEST_ASSERT_FALSE(reference.isValid());
    reference.establish();
    TEST_ASSERT_TRUE(reference.isValid());
    reference.invalidate();
    TEST_ASSERT_FALSE(reference.isValid());
}

static void test_maintenance_gate_requires_lid_and_spread_reference() {
    MaintenanceSetupGate gate;
    TEST_ASSERT_FALSE(gate.mayRotateCarousel());
    gate.verifySpreadReference();
    TEST_ASSERT_FALSE(gate.mayRotateCarousel());
    gate.verifyLidOpen();
    TEST_ASSERT_FALSE(gate.mayRotateCarousel());
    gate.verifySpreadReference();
    TEST_ASSERT_TRUE(gate.mayRotateCarousel());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_fresh_seek_requires_new_edge_when_sensor_starts_inactive);
    RUN_TEST(test_fresh_seek_clears_initial_active_level_before_new_edge);
    RUN_TEST(test_fresh_seek_fails_at_one_revolution_without_edge);
    RUN_TEST(test_fresh_seek_fails_when_interrupted);
    RUN_TEST(test_spread_reference_is_invalid_until_established);
    RUN_TEST(test_maintenance_gate_requires_lid_and_spread_reference);
    return UNITY_END();
}
