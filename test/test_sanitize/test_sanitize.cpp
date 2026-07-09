#include <unity.h>
#include "test_common.h"

void setUp(void) {}
void tearDown(void) {}

String sanitizeTableName(String name) {
    name.trim();
    name.replace("/", "");
    name.replace("\\", "");
    name.replace("..", "");
    return name;
}

void test_trim_whitespace() {
    String r = sanitizeTableName("  my_table  ");
    TEST_ASSERT_EQUAL_STRING("my_table", r.c_str());
}

void test_strip_slashes() {
    String r = sanitizeTableName("a/b/c");
    TEST_ASSERT_EQUAL_STRING("abc", r.c_str());
}

void test_strip_backslashes() {
    String r = sanitizeTableName("a\\b\\c");
    TEST_ASSERT_EQUAL_STRING("abc", r.c_str());
}

void test_strip_dotdot() {
    String r = sanitizeTableName("../etc/passwd");
    TEST_ASSERT_EQUAL_STRING("etcpasswd", r.c_str());
}

void test_mixed_malicious() {
    String r = sanitizeTableName(" /../../../etc/passwd ");
    TEST_ASSERT_EQUAL_STRING("etcpasswd", r.c_str());
}

void test_clean_name_unchanged() {
    String r = sanitizeTableName("users");
    TEST_ASSERT_EQUAL_STRING("users", r.c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_trim_whitespace);
    RUN_TEST(test_strip_slashes);
    RUN_TEST(test_strip_backslashes);
    RUN_TEST(test_strip_dotdot);
    RUN_TEST(test_mixed_malicious);
    RUN_TEST(test_clean_name_unchanged);
    return UNITY_END();
}
