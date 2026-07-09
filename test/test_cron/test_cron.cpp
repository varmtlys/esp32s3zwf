#include <unity.h>
#include <ctime>
#include <cstring>
#include <cstdlib>
#include "test_common.h"

void setUp(void) {}
void tearDown(void) {}

bool cronMatch(const char* cron, struct tm* t) {
    if (!cron || strlen(cron) < 5) return false;
    char buf[64];
    strncpy(buf, cron, 63);
    buf[63] = '\0';

    char* fields[5];
    int i = 0;
    char* saveptr1;
    char* p = strtok_r(buf, " ", &saveptr1);
    while (p && i < 5) {
        fields[i++] = p;
        p = strtok_r(NULL, " ", &saveptr1);
    }
    if (i < 5) return false;

    auto match = [](const char* f, int val, bool isWeekday = false) -> bool {
        if (strcmp(f, "*") == 0) return true;
        int n = atoi(f);
        if (isWeekday && n == 7) n = 0;
        return (n == val);
    };

    if (!match(fields[0], t->tm_min)) return false;
    if (!match(fields[1], t->tm_hour)) return false;
    if (!match(fields[2], t->tm_mday)) return false;
    if (!match(fields[3], t->tm_mon + 1)) return false;
    if (!match(fields[4], t->tm_wday, true)) return false;

    return true;
}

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
    return UNITY_END();
}
