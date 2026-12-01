#include <unity.h>
#include "cooldown_budget.h"

static void test_budget_is_window_minus_elapsed_minus_reserve() {
    using namespace cooldown_budget;
    // 25 s cycle, 3 s temperature check, 15 s pour reserve.
    TEST_ASSERT_EQUAL_UINT32(7000, budgetMs(25000, 3000));
    TEST_ASSERT_EQUAL_UINT32(10000, budgetMs(25000, 0));
}

static void test_budget_follows_cycle_time() {
    using namespace cooldown_budget;
    TEST_ASSERT_EQUAL_UINT32(12000, budgetMs(30000, 3000));
    TEST_ASSERT_EQUAL_UINT32(2000, budgetMs(20000, 3000));
}

static void test_no_budget_when_reserve_fills_the_rest() {
    using namespace cooldown_budget;
    TEST_ASSERT_EQUAL_UINT32(0, budgetMs(18000, 3000));
    TEST_ASSERT_EQUAL_UINT32(0, budgetMs(18000, 5000));
}

static void test_no_budget_when_window_shorter_than_reserve() {
    using namespace cooldown_budget;
    TEST_ASSERT_EQUAL_UINT32(0, budgetMs(10000, 0));
    TEST_ASSERT_EQUAL_UINT32(0, budgetMs(10000, 3000));
}

static void test_no_budget_when_window_already_over() {
    using namespace cooldown_budget;
    TEST_ASSERT_EQUAL_UINT32(0, budgetMs(25000, 25000));
    TEST_ASSERT_EQUAL_UINT32(0, budgetMs(25000, 40000));
    TEST_ASSERT_EQUAL_UINT32(0, budgetMs(0, 0));
}

static void test_expired_at_budget_not_before() {
    using namespace cooldown_budget;
    TEST_ASSERT_FALSE(expired(6999, 7000));
    TEST_ASSERT_TRUE(expired(7000, 7000));
    TEST_ASSERT_TRUE(expired(7250, 7000));
    TEST_ASSERT_TRUE(expired(0, 0));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_budget_is_window_minus_elapsed_minus_reserve);
    RUN_TEST(test_budget_follows_cycle_time);
    RUN_TEST(test_no_budget_when_reserve_fills_the_rest);
    RUN_TEST(test_no_budget_when_window_shorter_than_reserve);
    RUN_TEST(test_no_budget_when_window_already_over);
    RUN_TEST(test_expired_at_budget_not_before);
    return UNITY_END();
}
