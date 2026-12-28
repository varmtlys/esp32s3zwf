#include <unity.h>
#include "test_common.h"

void test_no_placeholders() {
    String r = resolveVariables("hello world", NULL);
    TEST_ASSERT_EQUAL_STRING("hello world", r.c_str());
}

void test_null_context() {
    String r = resolveVariables("{{x.y}}", NULL);
    TEST_ASSERT_EQUAL_STRING("{{x.y}}", r.c_str());
}

void test_simple_string_resolve() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddStringToObject(node, "msg", "hello");
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.msg}}", ctx);
    TEST_ASSERT_EQUAL_STRING("hello", r.c_str());
    cJSON_Delete(ctx);
}

void test_number_resolve() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddNumberToObject(node, "count", 42);
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.count}}", ctx);
    TEST_ASSERT_EQUAL_STRING("42", r.c_str());
    cJSON_Delete(ctx);
}

void test_bool_resolve() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddBoolToObject(node, "ok", 1);
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.ok}}", ctx);
    TEST_ASSERT_EQUAL_STRING("true", r.c_str());
    cJSON_Delete(ctx);
}

void test_nested_path() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* inner = cJSON_CreateObject();
    cJSON_AddStringToObject(inner, "city", "Moscow");
    cJSON* node = cJSON_CreateObject();
    cJSON_AddItemToObject(node, "address", inner);
    cJSON_AddItemToObject(ctx, "user", node);
    String r = resolveVariables("{{user.address.city}}", ctx);
    TEST_ASSERT_EQUAL_STRING("Moscow", r.c_str());
    cJSON_Delete(ctx);
}

void test_array_index() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* arr = cJSON_CreateArray();
    cJSON_AddItemToArray(arr, cJSON_CreateString("first"));
    cJSON_AddItemToArray(arr, cJSON_CreateString("second"));
    cJSON* node = cJSON_CreateObject();
    cJSON_AddItemToObject(node, "items", arr);
    cJSON_AddItemToObject(ctx, "n1", node);
    TEST_ASSERT_EQUAL_STRING("first", resolveVariables("{{n1.items.0}}", ctx).c_str());
    TEST_ASSERT_EQUAL_STRING("second", resolveVariables("{{n1.items.1}}", ctx).c_str());
    cJSON_Delete(ctx);
}

void test_multiple_placeholders() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* a = cJSON_CreateObject();
    cJSON_AddStringToObject(a, "x", "A");
    cJSON_AddItemToObject(ctx, "n1", a);
    cJSON* b = cJSON_CreateObject();
    cJSON_AddStringToObject(b, "x", "B");
    cJSON_AddItemToObject(ctx, "n2", b);
    String r = resolveVariables("{{n1.x}}-{{n2.x}}", ctx);
    TEST_ASSERT_EQUAL_STRING("A-B", r.c_str());
    cJSON_Delete(ctx);
}

String resolveWith(const char* text, const char* context, int mode = VAR_PLAIN) {
    cJSON* ctx = cJSON_Parse(context);
    String r = resolveVariables(text, ctx, mode);
    cJSON_Delete(ctx);
    return r;
}

void test_numbers_keep_their_value() {
    const char* ctx = "{\"w\":{\"id\":123456789,\"chat\":-1001234567890,\"lat\":55.7558,\"small\":0.004}}";
    TEST_ASSERT_EQUAL_STRING("123456789", resolveWith("{{w.id}}", ctx).c_str());
    TEST_ASSERT_EQUAL_STRING("-1001234567890", resolveWith("{{w.chat}}", ctx).c_str());
    TEST_ASSERT_EQUAL_STRING("55.7558", resolveWith("{{w.lat}}", ctx).c_str());
    TEST_ASSERT_EQUAL_STRING("0.004", resolveWith("{{w.small}}", ctx).c_str());
}

void test_nested_placeholder() {
    const char* ctx = "{\"t\":{\"rows\":[{\"n\":\"a\"},{\"n\":\"b\"}]},\"l\":{\"index\":1}}";
    TEST_ASSERT_EQUAL_STRING("b!", resolveWith("{{t.rows.{{l.index}}.n}}!", ctx).c_str());
}

void test_values_are_not_expanded_again() {
    const char* ctx = "{\"w\":{\"body\":\"{{w.body}}{{w.body}}{{w.body}}\"}}";
    TEST_ASSERT_EQUAL_STRING("{{w.body}}{{w.body}}{{w.body}}", resolveWith("{{w.body}}", ctx).c_str());
}

void test_json_mode_escapes_only_inside_strings() {
    const char* ctx = "{\"a\":{\"msg\":\"say \\\"hi\\\"\\n\",\"raw\":\"{\\\"k\\\":1}\",\"n\":5}}";
    TEST_ASSERT_EQUAL_STRING("{\"m\":\"> say \\\"hi\\\"\\n\",\"r\":{\"k\":1},\"n\":5}",
        resolveWith("{\"m\":\"> {{a.msg}}\",\"r\":{{a.raw}},\"n\":{{a.n}}}", ctx, VAR_JSON).c_str());
}

void test_unbalanced_braces() {
    const char* ctx = "{\"a\":{\"b\":1}}";
    TEST_ASSERT_EQUAL_STRING("{{ x 1", resolveWith("{{ x {{a.b}}", ctx).c_str());
    TEST_ASSERT_EQUAL_STRING("1 }} {{", resolveWith("{{a.b}} }} {{", ctx).c_str());
    TEST_ASSERT_EQUAL_STRING("{{", resolveWith("{{", ctx).c_str());
}

void test_missing_key() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddStringToObject(node, "msg", "ok");
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.missing}}", ctx);
    TEST_ASSERT_EQUAL_STRING("{{n1.missing}}", r.c_str());
    cJSON_Delete(ctx);
}

void test_missing_node() {
    cJSON* ctx = cJSON_CreateObject();
    String r = resolveVariables("{{ghost.val}}", ctx);
    TEST_ASSERT_EQUAL_STRING("{{ghost.val}}", r.c_str());
    cJSON_Delete(ctx);
}

void test_url_encode() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddStringToObject(node, "q", "hello world&foo=bar");
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.q}}", ctx, VAR_URL);
    TEST_ASSERT_EQUAL_STRING("hello%20world%26foo%3Dbar", r.c_str());
    cJSON_Delete(ctx);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_no_placeholders);
    RUN_TEST(test_null_context);
    RUN_TEST(test_simple_string_resolve);
    RUN_TEST(test_number_resolve);
    RUN_TEST(test_bool_resolve);
    RUN_TEST(test_nested_path);
    RUN_TEST(test_array_index);
    RUN_TEST(test_multiple_placeholders);
    RUN_TEST(test_numbers_keep_their_value);
    RUN_TEST(test_nested_placeholder);
    RUN_TEST(test_values_are_not_expanded_again);
    RUN_TEST(test_json_mode_escapes_only_inside_strings);
    RUN_TEST(test_unbalanced_braces);
    RUN_TEST(test_missing_key);
    RUN_TEST(test_missing_node);
    RUN_TEST(test_url_encode);
    return UNITY_END();
}
