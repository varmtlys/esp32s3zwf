#include <unity.h>
#include "test_common.h"

void setUp(void) {}
void tearDown(void) {}

float evaluateArithmetic(String expr) {
    expr.trim();
    if (expr.length() == 0) return 0;
    for (int i = expr.length() - 1; i >= 0; i--) {
        if (expr[i] == '+' || expr[i] == '-') {
            float left = evaluateArithmetic(expr.substring(0, i));
            float right = evaluateArithmetic(expr.substring(i + 1));
            return (expr[i] == '+') ? left + right : left - right;
        }
    }
    for (int i = expr.length() - 1; i >= 0; i--) {
        if (expr[i] == '*' || expr[i] == '/') {
            float left = evaluateArithmetic(expr.substring(0, i));
            float right = evaluateArithmetic(expr.substring(i + 1));
            if (right == 0) return 0;
            return (expr[i] == '*') ? left * right : left / right;
        }
    }
    return expr.toFloat();
}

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
    return UNITY_END();
}
