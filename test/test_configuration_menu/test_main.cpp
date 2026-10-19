#include <unity.h>
#include "configuration_menu.h"

void setUp() {}
void tearDown() {}

static void test_menu_has_all_settings_and_actions() {
    TEST_ASSERT_EQUAL_INT(10, configuration_menu::SETTING_COUNT);
    TEST_ASSERT_EQUAL_INT(10, configuration_menu::SAVE_INDEX);
    TEST_ASSERT_EQUAL_INT(11, configuration_menu::BACK_INDEX);
    TEST_ASSERT_EQUAL_INT(12, configuration_menu::ENTRY_COUNT);
    TEST_ASSERT_EQUAL_INT(7, configuration_menu::VISIBLE_ROW_COUNT);
}

static void test_menu_selection_wraps_in_both_directions() {
    TEST_ASSERT_EQUAL_INT(1, configuration_menu::nextIndex(0, 1));
    TEST_ASSERT_EQUAL_INT(0, configuration_menu::nextIndex(1, -1));
    TEST_ASSERT_EQUAL_INT(11, configuration_menu::nextIndex(0, -1));
    TEST_ASSERT_EQUAL_INT(0, configuration_menu::nextIndex(11, 1));
    TEST_ASSERT_EQUAL_INT(4, configuration_menu::nextIndex(4, 0));
}

static void test_selected_row_stays_in_visible_window() {
    TEST_ASSERT_EQUAL_INT(0, configuration_menu::firstVisibleIndex(0));
    TEST_ASSERT_EQUAL_INT(0, configuration_menu::firstVisibleIndex(6));
    TEST_ASSERT_EQUAL_INT(1, configuration_menu::firstVisibleIndex(7));
    TEST_ASSERT_EQUAL_INT(3, configuration_menu::firstVisibleIndex(9));
    TEST_ASSERT_EQUAL_INT(4, configuration_menu::firstVisibleIndex(10));
    TEST_ASSERT_EQUAL_INT(5, configuration_menu::firstVisibleIndex(11));

    const int last = configuration_menu::ENTRY_COUNT - 1;
    const int first = configuration_menu::firstVisibleIndex(last);
    TEST_ASSERT_TRUE(last >= first);
    TEST_ASSERT_TRUE(last < first + configuration_menu::VISIBLE_ROW_COUNT);
}

static void test_adjustments_require_selected_setting_to_be_in_edit_mode() {
    TEST_ASSERT_FALSE(configuration_menu::canAdjust(0, false));
    TEST_ASSERT_TRUE(configuration_menu::canAdjust(0, true));
    TEST_ASSERT_FALSE(configuration_menu::canAdjust(configuration_menu::SAVE_INDEX, true));
    TEST_ASSERT_FALSE(configuration_menu::canAdjust(configuration_menu::BACK_INDEX, true));
}

static void test_preheat_bypass_is_a_setting_with_edit_gating() {
    TEST_ASSERT_TRUE(configuration_menu::isSettingIndex(8));
    TEST_ASSERT_TRUE(configuration_menu::canAdjust(8, true));
    TEST_ASSERT_FALSE(configuration_menu::canAdjust(8, false));
}

static void test_ccw_pwm_drop_is_a_setting_with_edit_gating() {
    TEST_ASSERT_TRUE(configuration_menu::isSettingIndex(9));
    TEST_ASSERT_TRUE(configuration_menu::canAdjust(9, true));
    TEST_ASSERT_FALSE(configuration_menu::canAdjust(9, false));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_menu_has_all_settings_and_actions);
    RUN_TEST(test_menu_selection_wraps_in_both_directions);
    RUN_TEST(test_selected_row_stays_in_visible_window);
    RUN_TEST(test_adjustments_require_selected_setting_to_be_in_edit_mode);
    RUN_TEST(test_preheat_bypass_is_a_setting_with_edit_gating);
    RUN_TEST(test_ccw_pwm_drop_is_a_setting_with_edit_gating);
    return UNITY_END();
}
