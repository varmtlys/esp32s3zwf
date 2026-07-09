#include <unity.h>
#include <cstdio>
#include "test_common.h"

void setUp(void) {}
void tearDown(void) {}

String resolveVariables(String input, cJSON* currentContext = NULL, bool urlEncode = false);

String resolveVariables(String input, cJSON* currentContext, bool urlEncode) {
    if (!currentContext) return input;
    bool found = true;
    int passes = 0;
    while (found && passes < 10) {
        found = false;
        passes++;
        int start = input.indexOf("{{");
        while (start != -1) {
            int end = input.indexOf("}}", start);
            if (end == -1) break;

            String placeholder = input.substring(start + 2, end);
            int dot = placeholder.indexOf('.');
            if (dot != -1) {
                String nodeId = placeholder.substring(0, dot);
                String path = placeholder.substring(dot + 1);

                cJSON* nodeCtx = cGet(currentContext, nodeId.c_str());
                if (nodeCtx) {
                    cJSON* current = nodeCtx;
                    int lastDot = 0;
                    int nextDot = path.indexOf('.');
                    bool fail = false;
                    while (nextDot != -1) {
                        String part = path.substring(lastDot, nextDot);
                        cJSON* child = NULL;
                        if (cJSON_IsArray(current) && part.length() > 0 && part.toInt() >= 0 && part.indexOf('.') == -1) {
                            child = cJSON_GetArrayItem(current, part.toInt());
                        } else {
                            child = cGet(current, part.c_str());
                        }
                        if (child) {
                            current = child;
                            lastDot = nextDot + 1;
                            nextDot = path.indexOf('.', lastDot);
                        } else {
                            fail = true; break;
                        }
                    }
                    if (!fail) {
                        String lastPart = path.substring(lastDot);
                        cJSON* val = NULL;
                        if (cJSON_IsArray(current) && lastPart.length() > 0 && lastPart.toInt() >= 0 && lastPart.indexOf('.') == -1) {
                            val = cJSON_GetArrayItem(current, lastPart.toInt());
                        } else {
                            val = cGet(current, lastPart.c_str());
                        }
                        if (val) {
                            String value;
                            if (cJSON_IsString(val)) value = val->valuestring;
                            else if (cJSON_IsNumber(val)) {
                                char numBuf[32];
                                snprintf(numBuf, 32, "%.2f", val->valuedouble);
                                value = String(numBuf);
                            }
                            else if (cJSON_IsBool(val)) value = cJSON_IsTrue(val) ? "true" : "false";
                            else {
                                char* s = cJSON_PrintUnformatted(val);
                                if (s) { value = String(s); cJSON_free(s); }
                            }

                            if (urlEncode) {
                                value.replace("%", "%25");
                                value.replace(" ", "%20");
                                value.replace("\n", "%0A");
                                value.replace("\r", "%0D");
                                value.replace("&", "%26");
                                value.replace("=", "%3D");
                                value.replace("?", "%3F");
                                value.replace("#", "%23");
                                value.replace("+", "%2B");
                            }
                            input = input.substring(0, start) + value + input.substring(end + 2);
                            found = true;
                            start = input.indexOf("{{", start + value.length());
                            if (start == -1) break;
                            continue;
                        }
                    }
                }
            }
            start = input.indexOf("{{", start + 1);
        }
    }
    return input;
}

void test_no_placeholders() {
    String r = resolveVariables("hello world", NULL, false);
    TEST_ASSERT_EQUAL_STRING("hello world", r.c_str());
}

void test_null_context() {
    String r = resolveVariables("{{x.y}}", NULL, false);
    TEST_ASSERT_EQUAL_STRING("{{x.y}}", r.c_str());
}

void test_simple_string_resolve() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddStringToObject(node, "msg", "hello");
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.msg}}", ctx, false);
    TEST_ASSERT_EQUAL_STRING("hello", r.c_str());
    cJSON_Delete(ctx);
}

void test_number_resolve() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddNumberToObject(node, "count", 42);
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.count}}", ctx, false);
    TEST_ASSERT_EQUAL_STRING("42.00", r.c_str());
    cJSON_Delete(ctx);
}

void test_bool_resolve() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddBoolToObject(node, "ok", 1);
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.ok}}", ctx, false);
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
    String r = resolveVariables("{{user.address.city}}", ctx, false);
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
    TEST_ASSERT_EQUAL_STRING("first", resolveVariables("{{n1.items.0}}", ctx, false).c_str());
    TEST_ASSERT_EQUAL_STRING("second", resolveVariables("{{n1.items.1}}", ctx, false).c_str());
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
    String r = resolveVariables("{{n1.x}}-{{n2.x}}", ctx, false);
    TEST_ASSERT_EQUAL_STRING("A-B", r.c_str());
    cJSON_Delete(ctx);
}

void test_recursive_resolve() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* a = cJSON_CreateObject();
    cJSON_AddStringToObject(a, "ref", "{{n2.val}}");
    cJSON_AddItemToObject(ctx, "n1", a);
    cJSON* b = cJSON_CreateObject();
    cJSON_AddStringToObject(b, "val", "final");
    cJSON_AddItemToObject(ctx, "n2", b);
    String r = resolveVariables("{{n1.ref}}", ctx, false);
    TEST_ASSERT_EQUAL_STRING("final", r.c_str());
    cJSON_Delete(ctx);
}

void test_missing_key() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddStringToObject(node, "msg", "ok");
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.missing}}", ctx, false);
    TEST_ASSERT_EQUAL_STRING("{{n1.missing}}", r.c_str());
    cJSON_Delete(ctx);
}

void test_missing_node() {
    cJSON* ctx = cJSON_CreateObject();
    String r = resolveVariables("{{ghost.val}}", ctx, false);
    TEST_ASSERT_EQUAL_STRING("{{ghost.val}}", r.c_str());
    cJSON_Delete(ctx);
}

void test_url_encode() {
    cJSON* ctx = cJSON_CreateObject();
    cJSON* node = cJSON_CreateObject();
    cJSON_AddStringToObject(node, "q", "hello world&foo=bar");
    cJSON_AddItemToObject(ctx, "n1", node);
    String r = resolveVariables("{{n1.q}}", ctx, true);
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
    RUN_TEST(test_recursive_resolve);
    RUN_TEST(test_missing_key);
    RUN_TEST(test_missing_node);
    RUN_TEST(test_url_encode);
    return UNITY_END();
}
