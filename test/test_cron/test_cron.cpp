#include <unity.h>
#include "test_common.h"

struct tm make_tm(int min, int hour, int mday, int mon, int wday, int year) {
    struct tm t = {};
    t.tm_min = min;
    t.tm_hour = hour;
    t.tm_mday = mday;
    t.tm_mon = mon;
    t.tm_wday = wday;
    t.tm_year = year - 1900;
    return t;
}

void test_null_cron() { TEST_ASSERT_FALSE(cronMatch(NULL, NULL)); }

void test_short_cron() {
    struct tm t = make_tm(0, 0, 1, 0, 0, 2025);
    TEST_ASSERT_FALSE(cronMatch("*", &t));
}

void test_fully_wildcard() {
    struct tm t = make_tm(30, 14, 15, 5, 3, 2025);
    TEST_ASSERT_TRUE(cronMatch("* * * * *", &t));
}

void test_exact_minute_match() {
    struct tm t = make_tm(30, 14, 15, 5, 3, 2025);
    TEST_ASSERT_TRUE(cronMatch("30 14 15 6 3", &t));
}

void test_exact_minute_mismatch() {
    struct tm t = make_tm(30, 14, 15, 5, 3, 2025);
    TEST_ASSERT_FALSE(cronMatch("31 14 15 6 3", &t));
}

void test_every_hour_at_minute_0() {
    struct tm on = make_tm(0, 8, 15, 5, 3, 2025);
    struct tm off = make_tm(1, 8, 15, 5, 3, 2025);
    TEST_ASSERT_TRUE(cronMatch("0 * * * *", &on));
    TEST_ASSERT_FALSE(cronMatch("0 * * * *", &off));
}

void test_specific_weekday() {
    struct tm mon = make_tm(0, 9, 2, 5, 1, 2025);
    struct tm tue = make_tm(0, 9, 3, 5, 2, 2025);
    TEST_ASSERT_TRUE(cronMatch("0 9 * * 1", &mon));
    TEST_ASSERT_FALSE(cronMatch("0 9 * * 1", &tue));
}

void test_weekday_7_equals_0() {
    struct tm sun = make_tm(0, 10, 1, 5, 0, 2025);
    TEST_ASSERT_TRUE(cronMatch("0 10 * * 7", &sun));
}

void test_midnight() {
    struct tm mid = make_tm(0, 0, 1, 0, 0, 2025);
    TEST_ASSERT_TRUE(cronMatch("0 0 * * *", &mid));
}

void test_month_mismatch() {
    struct tm t = make_tm(0, 12, 1, 0, 0, 2025);
    TEST_ASSERT_FALSE(cronMatch("0 12 1 2 *", &t));
    TEST_ASSERT_TRUE(cronMatch("0 12 1 1 *", &t));
}

int hits(const char* cron) {  // matches during 08:00-08:59
    int n = 0;
    for (int m = 0; m < 60; m++) {
        struct tm t = make_tm(m, 8, 15, 5, 1, 2025);
        n += cronMatch(cron, &t);
    }
    return n;
}

void test_steps_ranges_lists() {
    TEST_ASSERT_EQUAL(12, hits("*/5 * * * *"));
    TEST_ASSERT_EQUAL(11, hits("0-10 * * * *"));
    TEST_ASSERT_EQUAL(2, hits("0,30 * * * *"));
    TEST_ASSERT_EQUAL(6, hits("0-10/2 * * * *"));
    TEST_ASSERT_EQUAL(3, hits("10/20 * * * *"));
    TEST_ASSERT_EQUAL(60, hits("* 6-9 * * 1-5"));
    TEST_ASSERT_EQUAL(0, hits("* 6-9 * * 6,7"));
}

void test_sunday_in_range() {
    struct tm sun = make_tm(0, 10, 1, 5, 0, 2025);
    TEST_ASSERT_TRUE(cronMatch("0 10 * * 5-7", &sun));
    TEST_ASSERT_TRUE(cronMatch("0 10 * * 0", &sun));
}

void test_either_day_field_is_enough() {
    struct tm mon15 = make_tm(0, 9, 15, 5, 1, 2025);
    TEST_ASSERT_TRUE(cronMatch("0 9 1 * 1", &mon15));   // not the 1st, but a Monday
    TEST_ASSERT_TRUE(cronMatch("0 9 15 * 5", &mon15));  // not a Friday, but the 15th
    TEST_ASSERT_FALSE(cronMatch("0 9 1 * 5", &mon15));
}

void test_syntax_errors() {
    struct tm t = make_tm(0, 0, 1, 0, 0, 2025);
    for (const char* c : {"abc * * * *", "60 * * * *", "* 24 * * *", "* * 0 * *", "* * * 13 *", "* * * * 8", "*/0 * * * *",
                          "5-1 * * * *", "1,, * * * *", "*5 * * * *", "* * * *", "* * * * * *", ""})
        TEST_ASSERT_EQUAL_MESSAGE(-1, cronCheck(c, &t), c);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_null_cron);
    RUN_TEST(test_short_cron);
    RUN_TEST(test_fully_wildcard);
    RUN_TEST(test_exact_minute_match);
    RUN_TEST(test_exact_minute_mismatch);
    RUN_TEST(test_every_hour_at_minute_0);
    RUN_TEST(test_specific_weekday);
    RUN_TEST(test_weekday_7_equals_0);
    RUN_TEST(test_midnight);
    RUN_TEST(test_month_mismatch);
    RUN_TEST(test_steps_ranges_lists);
    RUN_TEST(test_sunday_in_range);
    RUN_TEST(test_either_day_field_is_enough);
    RUN_TEST(test_syntax_errors);
    return UNITY_END();
}
