// Access rules and data safety of the HTTP API
#include <unity.h>
#include "test_common.h"

void applyTimeZone() {}
void applyTunnelConfig(cJSON* doc) { tunnelToken = cStr(doc, "token"); }

#include "web_server.h"

const char* FLOW = "{\"nodes\":[{\"id\":\"s\",\"type\":\"start\",\"config\":{\"mode\":\"webhook\",\"path\":\"hook\",\"enabled\":true}}],\"connections\":[]}";

void login(const char* pass) { server.user = "admin"; server.pass = pass; }

void test_password_guards_everything_but_webhooks() {
    adminPass = "longpassword";
    login("");
    int guarded = 0;
    for (auto& r : server.routes) {
        TEST_ASSERT_EQUAL_MESSAGE(401, server.request((HTTPMethod)r.first.second, r.first.first.c_str(), "{}", "f"), r.first.first.c_str());
        guarded++;
    }
    TEST_ASSERT_GREATER_THAN(15, guarded);
    TEST_ASSERT_EQUAL(401, server.request(HTTP_GET, "/nope"));
    TEST_ASSERT_EQUAL_MESSAGE(0, Update.written, "firmware was written without a login");
    TEST_ASSERT_EQUAL(0, ESP.restarts);
    TEST_ASSERT_EQUAL(404, server.request(HTTP_POST, "/webhook/nope"));
    login("longpassword");
    TEST_ASSERT_EQUAL(200, server.request(HTTP_GET, "/api/status"));
    adminPass = "";
}

void test_other_sites_are_refused() {
    server.headers["Origin"] = "http://evil.example";
    TEST_ASSERT_EQUAL(403, server.request(HTTP_POST, "/api/flow", FLOW, "f"));
    TEST_ASSERT_EQUAL(403, server.request(HTTP_POST, "/api/ota"));
    TEST_ASSERT_EQUAL(0, Update.written);
    server.headers["Origin"] = "null";
    TEST_ASSERT_EQUAL(403, server.request(HTTP_POST, "/api/stop"));
    server.headers["Origin"] = "http://192.168.1.5";
    TEST_ASSERT_EQUAL(200, server.request(HTTP_POST, "/api/stop"));
    server.headers.clear();
}

void test_flow_round_trip() {
    TEST_ASSERT_EQUAL(404, server.request(HTTP_GET, "/api/flow", "", "f"));
    TEST_ASSERT_EQUAL(200, server.request(HTTP_POST, "/api/flow", FLOW, "../f"));
    TEST_ASSERT_EQUAL(1, g_fs.count("/flows/f.json"));
    TEST_ASSERT_EQUAL(200, server.request(HTTP_GET, "/api/flow", "", "f"));
    TEST_ASSERT_EQUAL_STRING(FLOW, server.body.c_str());
    TEST_ASSERT_EQUAL(200, server.request(HTTP_GET, "/api/flows"));
    TEST_ASSERT_EQUAL_STRING("[{\"name\":\"f\",\"enabled\":true}]", server.body.c_str());
    TEST_ASSERT_EQUAL(200, server.request(HTTP_POST, "/webhook/hook", "{}"));
}

void test_bad_input_keeps_the_saved_flow() {
    for (const char* bad : {"", "{", "[]", "{}", "{\"nodes\":1}"}) TEST_ASSERT_EQUAL_MESSAGE(400, server.request(HTTP_POST, "/api/flow", bad, "f"), bad);
    g_fsLimit = 5;
    TEST_ASSERT_EQUAL(500, server.request(HTTP_POST, "/api/flow", "{\"nodes\":[]}", "f"));
    TEST_ASSERT_EQUAL(500, server.request(HTTP_POST, "/api/flow/status", "", "f"));
    g_fsLimit = SIZE_MAX;
    TEST_ASSERT_EQUAL_STRING(FLOW, g_fs["/flows/f.json"].c_str());
    TEST_ASSERT_EQUAL(400, server.request(HTTP_POST, "/api/flow", FLOW, "/"));
}

void test_existing_table_is_not_cleared() {
    g_fs["/tables/t.json"] = "[1]";
    TEST_ASSERT_EQUAL(409, server.request(HTTP_POST, "/api/table", "", "t"));
    TEST_ASSERT_EQUAL(200, server.request(HTTP_GET, "/api/table/data", "", "t"));
    TEST_ASSERT_EQUAL_STRING("[1]", server.body.c_str());
}

void test_secrets_are_kept_and_not_shown() {
    tunnelToken = "tunnel-secret";
    TEST_ASSERT_EQUAL(200, server.request(HTTP_POST, "/api/tunnel/config", "{\"enabled\":true,\"host\":\"h\",\"port\":443,\"token\":\"\"}"));
    TEST_ASSERT_EQUAL_STRING("tunnel-secret", tunnelToken.c_str());
    TEST_ASSERT_EQUAL(200, server.request(HTTP_GET, "/api/tunnel/config"));
    TEST_ASSERT_EQUAL(-1, server.body.indexOf("tunnel-secret"));

    TEST_ASSERT_EQUAL(400, server.request(HTTP_POST, "/api/settings", "{\"pass\":\"short\"}"));
    TEST_ASSERT_EQUAL(200, server.request(HTTP_POST, "/api/settings", "{\"pass\":\"longpassword\"}"));
    login("longpassword");
    TEST_ASSERT_EQUAL(200, server.request(HTTP_POST, "/api/settings", "{\"tz\":\"MSK-3\"}"));
    TEST_ASSERT_EQUAL_STRING("longpassword", adminPass.c_str());
    server.request(HTTP_GET, "/api/settings");
    TEST_ASSERT_EQUAL_STRING("{\"hasPass\":true,\"tz\":\"MSK-3\"}", server.body.c_str());

    strcpy(wifi_ssid, "home");
    strcpy(wifi_pass, "wifi-secret");
    TEST_ASSERT_EQUAL(400, server.request(HTTP_POST, "/api/wifi", "{\"pass\":\"12345678\"}"));
    TEST_ASSERT_EQUAL(0, ESP.restarts);
    TEST_ASSERT_EQUAL(200, server.request(HTTP_POST, "/api/wifi", "{\"ssid\":\"home\",\"pass\":\"\"}"));
    TEST_ASSERT_EQUAL_STRING("{\"ssid\":\"home\",\"pass\":\"wifi-secret\"}", g_fs["/wifi.json"].c_str());
    TEST_ASSERT_EQUAL(1, ESP.restarts);
}

void test_firmware_upload() {
    ESP.restarts = 0;
    Update.bad = true;
    TEST_ASSERT_EQUAL(400, server.request(HTTP_POST, "/api/ota"));
    TEST_ASSERT_EQUAL_STRING("bad image", server.body.c_str());
    TEST_ASSERT_EQUAL(0, ESP.restarts);
    Update.bad = false;
    TEST_ASSERT_EQUAL(200, server.request(HTTP_POST, "/api/ota"));
    TEST_ASSERT_EQUAL(1, ESP.restarts);
}

int main() {
    initWebhookWorker();
    setupRoutes();
    UNITY_BEGIN();
    RUN_TEST(test_password_guards_everything_but_webhooks);
    RUN_TEST(test_other_sites_are_refused);
    RUN_TEST(test_flow_round_trip);
    RUN_TEST(test_bad_input_keeps_the_saved_flow);
    RUN_TEST(test_existing_table_is_not_cleared);
    RUN_TEST(test_secrets_are_kept_and_not_shown);
    RUN_TEST(test_firmware_upload);
    return UNITY_END();
}
