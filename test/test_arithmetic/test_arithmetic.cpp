#include <unity.h>
#include "test_common.h"

void test_empty() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, evaluateArithmetic(""));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, evaluateArithmetic("  "));
}

void test_single_number() {
    TEST_ASSERT_EQUAL_FLOAT(42.0f, evaluateArithmetic("42"));
    TEST_ASSERT_EQUAL_FLOAT(3.14f, evaluateArithmetic("3.14"));
}

void test_simple_add() { TEST_ASSERT_EQUAL_FLOAT(5.0f, evaluateArithmetic("2+3")); }
void test_simple_sub() { TEST_ASSERT_EQUAL_FLOAT(7.0f, evaluateArithmetic("10-3")); }
void test_simple_mul() { TEST_ASSERT_EQUAL_FLOAT(12.0f, evaluateArithmetic("3*4")); }
void test_simple_div() { TEST_ASSERT_EQUAL_FLOAT(3.0f, evaluateArithmetic("9/3")); }

void test_precedence_mul_over_add() { TEST_ASSERT_EQUAL_FLOAT(14.0f, evaluateArithmetic("2+3*4")); }
void test_precedence_mul_over_sub() { TEST_ASSERT_EQUAL_FLOAT(2.0f, evaluateArithmetic("10-2*4")); }
void test_left_to_right_add_sub() { TEST_ASSERT_EQUAL_FLOAT(4.0f, evaluateArithmetic("10-3-3")); }
void test_left_to_right_mul_div() { TEST_ASSERT_EQUAL_FLOAT(16.0f, evaluateArithmetic("8/2*4")); }
void test_division_by_zero() { TEST_ASSERT_EQUAL_FLOAT(0.0f, evaluateArithmetic("5/0")); }

void test_unary_minus() {
    TEST_ASSERT_EQUAL_FLOAT(-6.0f, evaluateArithmetic("3 * -2"));
    TEST_ASSERT_EQUAL_FLOAT(15.0f, evaluateArithmetic("10 - -5"));
}
void test_parentheses() { TEST_ASSERT_EQUAL_FLOAT(20.0f, evaluateArithmetic("(2+3)*4")); }
void test_keeps_double_precision() { TEST_ASSERT_TRUE(evaluateArithmetic("1782000001 + 1") == 1782000002.0); }
void test_text_is_rejected() {
    for (const char* t : {"all-good", "https://a.b/c", "5 +", "(1", "1 2", ""}) {
        bool ok = true;
        evaluateArithmetic(t, &ok);
        TEST_ASSERT_FALSE_MESSAGE(ok, t);
    }
}
void test_deep_nesting_is_rejected() {
    bool ok = true;
    evaluateArithmetic(String(std::string(5000, '(')), &ok);
    TEST_ASSERT_FALSE(ok);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_empty);
    RUN_TEST(test_single_number);
    RUN_TEST(test_simple_add);
    RUN_TEST(test_simple_sub);
    RUN_TEST(test_simple_mul);
    RUN_TEST(test_simple_div);
    RUN_TEST(test_precedence_mul_over_add);
    RUN_TEST(test_precedence_mul_over_sub);
    RUN_TEST(test_left_to_right_add_sub);
    RUN_TEST(test_left_to_right_mul_div);
    RUN_TEST(test_division_by_zero);
    RUN_TEST(test_unary_minus);
    RUN_TEST(test_parentheses);
    RUN_TEST(test_keeps_double_precision);
    RUN_TEST(test_text_is_rejected);
    RUN_TEST(test_deep_nesting_is_rejected);
    return UNITY_END();
}
