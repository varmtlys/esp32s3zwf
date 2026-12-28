// Runs whole flows through the real engine
#include <unity.h>
#include "test_common.h"

typedef std::string Str;

cJSON* run(const Str& nodes, const Str& conns, const char* start, const char* context = "{}") {
    cJSON* flow = cJSON_Parse(("{\"nodes\":[" + nodes + "],\"connections\":[" + conns + "]}").c_str());
    TEST_ASSERT_NOT_NULL_MESSAGE(flow, "test flow is not valid JSON");
    cJSON* ctx = cJSON_Parse(context);
    stopExecution = false;
    g_events.clear();
    startFlowFromNodes({{start, "", ""}}, flow, "f", ctx);
    cJSON_Delete(flow);
    return ctx;
}
Str wire(const char* from, const char* port, const char* to) {
    return Str("{\"from\":\"") + from + "\",\"fromPort\":\"" + port + "\",\"to\":\"" + to + "\"}";
}
Str node(const char* id, const char* type, const Str& config = "{}") {
    return Str("{\"id\":\"") + id + "\",\"type\":\"" + type + "\",\"config\":" + config + "}";
}
int executions(const char* id) {
    int n = 0;
    for (auto& e : g_events) n += e == Str("{\"event\":\"executing\",\"nodeId\":\"") + id + "\"}";
    return n;
}
bool logged(const char* text) {
    for (auto& e : g_events) if (e.find(text) != Str::npos) return true;
    return false;
}
int runTasks() {
    int n = 0;
    while (!g_tasks.empty()) {
        auto t = g_tasks[0];
        g_tasks.erase(g_tasks.begin());
        t.first(t.second);
        n++;
    }
    return n;
}
// Ticks the scheduler once a second and returns the number of runs
int tick(int seconds) {
    int n = 0;
    for (int i = 0; i < seconds; i++) { checkAndRunSchedules(); n += runTasks(); g_us += 1000000; }
    return n;
}
Str scheduled(const Str& extra) {
    return "{\"nodes\":[" + node("s", "start", "{\"mode\":\"schedule\",\"enabled\":true," + extra + "}") + "],\"connections\":[]}";
}
void reboot() { flowState.clear(); g_us = 0; rebuildWebhookCache(); }
void install(const Str& flow) {
    g_fs.clear();
    g_fs["/flows/f.json"] = flow;
    g_epoch = 1782000000;  // clock is set
    reboot();
    g_fsWrites = 0;
}

void test_http_status_equals_200() {
    cJSON* c = run(node("h", "http", "{\"url\":\"http://x\"}") + "," + node("c", "condition", "{\"value1\":\"{{h.status}}\",\"op\":\"==\",\"value2\":\"200\"}"),
                   wire("h", "out", "c"), "h");
    TEST_ASSERT_TRUE(cBool(cGet(c, "c"), "result"));
    cJSON_Delete(c);
}

void test_transform() {
    cJSON* c = run(node("t", "transform", "{\"script\":\"SET text = all-good\\nSET date = {{a.date}}\\nSET lit = \\\"2026-12-27\\\"\\nSET total = {{a.x}} + 20\\nSET avg = {{t.total}} / 2\\nSET url = https://a.b/c\"}"),
                   "", "t", "{\"a\":{\"date\":\"2026-12-27\",\"x\":10}}");
    TEST_ASSERT_EQUAL_STRING("{\"text\":\"all-good\",\"date\":\"2026-12-27\",\"lit\":\"2026-12-27\",\"total\":30,\"avg\":15,\"url\":\"https://a.b/c\"}",
                             cSerialize(cGet(c, "t")).c_str());
    cJSON_Delete(c);
}

void test_every_event_is_valid_json() {
    g_httpReply = "{\"a\":\"b\"}";
    cJSON* c = run(node("h", "http", "{\"url\":\"http://x\"}") + "," + node("c", "condition", "{\"value1\":\"{{h.json}}\",\"op\":\"contains\",\"value2\":\"b\"}"),
                   wire("h", "out", "c"), "h");
    cJSON_Delete(c);
    for (auto& e : g_events) {
        cJSON* j = cJSON_Parse(e.c_str());
        TEST_ASSERT_NOT_NULL_MESSAGE(j, e.c_str());
        cJSON_Delete(j);
    }
    TEST_ASSERT_TRUE(logged("> h [http]"));
}

void test_json_body_is_escaped() {
    cJSON* c = run(node("h", "http", "{\"url\":\"http://x\",\"method\":\"POST\",\"body\":\"{\\\"m\\\":\\\"{{a.m}}\\\"}\"}"), "", "h", "{\"a\":{\"m\":\"say \\\"hi\\\"\"}}");
    TEST_ASSERT_EQUAL_STRING("{\"m\":\"say \\\"hi\\\"\"}", g_httpBody.c_str());
    cJSON_Delete(c);
}

// --- loops
void test_long_loop_completes() {
    cJSON* c = run(node("l", "loop", "{\"count\":600}") + "," + node("t", "transform") + "," + node("e", "transform"),
                   wire("l", "body", "t") + "," + wire("t", "out", "l") + "," + wire("l", "done", "e"), "l");
    TEST_ASSERT_EQUAL(600, executions("t"));
    TEST_ASSERT_EQUAL(1, executions("e"));
    cJSON_Delete(c);
}

void test_endless_flow_is_reported() {
    cJSON* c = run(node("a", "transform") + "," + node("b", "transform"), wire("a", "out", "b") + "," + wire("b", "out", "a"), "a");
    TEST_ASSERT_TRUE(logged("aborted"));
    cJSON_Delete(c);
    // Doubles on every pass: must stop long before the step limit
    c = run(node("a", "transform") + "," + node("b", "transform") + "," + node("c", "transform"),
            wire("a", "out", "b") + "," + wire("a", "out", "c") + "," + wire("b", "out", "a") + "," + wire("c", "out", "a"), "a");
    TEST_ASSERT_TRUE(logged("aborted"));
    TEST_ASSERT_LESS_THAN(1000, executions("a"));
    cJSON_Delete(c);
}

void test_broken_inner_loop_restarts_on_next_outer_pass() {
    // An empty loop_id means the innermost loop
    for (const char* target : {"i", ""}) {
        cJSON* c = run(node("o", "loop", "{\"count\":4}") + "," + node("i", "loop", "{\"count\":3}") + "," + node("b", "break_loop", Str("{\"loop_id\":\"") + target + "\"}") + "," + node("e", "transform"),
                       wire("o", "body", "i") + "," + wire("i", "body", "b") + "," + wire("i", "done", "o") + "," + wire("o", "done", "e"), "o");
        TEST_ASSERT_EQUAL(4, executions("b"));
        TEST_ASSERT_EQUAL(1, executions("e"));
        cJSON_Delete(c);
    }
}

void test_break_after_inner_loop_hits_outer() {
    cJSON* c = run(node("o", "loop", "{\"count\":5}") + "," + node("i", "loop", "{\"count\":2}") + "," + node("x", "transform") + "," + node("b", "break_loop", "{\"loop_id\":\"\"}") + "," + node("e", "transform"),
                   wire("o", "body", "i") + "," + wire("i", "body", "x") + "," + wire("x", "out", "i") + "," + wire("i", "done", "b") + "," + wire("o", "done", "e"), "o");
    TEST_ASSERT_EQUAL(1, executions("o"));
    TEST_ASSERT_EQUAL(2, executions("x"));
    TEST_ASSERT_EQUAL(1, executions("e"));
    cJSON_Delete(c);
}

void test_inner_body_can_continue_outer_loop() {
    cJSON* c = run(node("o", "loop", "{\"count\":3}") + "," + node("i", "loop", "{\"count\":5}") + "," + node("x", "transform") + "," + node("e", "transform"),
                   wire("o", "body", "i") + "," + wire("i", "body", "x") + "," + wire("x", "out", "o") + "," + wire("o", "done", "e"), "o");
    TEST_ASSERT_EQUAL(3, executions("x"));
    TEST_ASSERT_EQUAL(1, executions("e"));
    cJSON_Delete(c);
}

void test_loop_array_nested_twice() {
    g_fs["/tables/t.json"] = "[{\"n\":\"a\"},{\"n\":\"b\"}]";
    cJSON* c = run(node("o", "loop", "{\"count\":2}") + "," + node("r", "read_table", "{\"table\":\"t\"}") + "," + node("l", "loop_array", "{\"array\":\"{{r.data}}\"}") + "," + node("x", "transform", "{\"script\":\"SET last = {{l.cur_data.n}}\"}"),
                   wire("o", "body", "r") + "," + wire("r", "out", "l") + "," + wire("l", "body", "x") + "," + wire("x", "out", "l") + "," + wire("l", "done", "o"), "o");
    TEST_ASSERT_EQUAL(4, executions("x"));
    TEST_ASSERT_EQUAL_STRING("b", cStr(cGet(c, "x"), "last"));
    cJSON_Delete(c);
}

// --- tables
void append(const char* data) {
    cJSON* c = run(node("w", "write_table", Str("{\"table\":\"t\",\"write_mode\":\"append\",\"data\":\"") + data + "\"}"), "", "w", "{\"a\":{\"m\":\"say \\\"hi\\\"\"}}");
    cJSON_Delete(c);
}
void test_append_to_table() {
    g_fs.clear();
    append("{\\\"v\\\":1}");
    append("{\\\"m\\\":\\\"{{a.m}}\\\"}");
    TEST_ASSERT_EQUAL_STRING("[{\"v\":1},{\"m\":\"say \\\"hi\\\"\"}]", g_fs["/tables/t.json"].c_str());
}
void test_unreadable_table_is_kept() {
    g_fs["/tables/t.json"] = "[{\"v\":1},{\"v\":";
    append("{\\\"v\\\":2}");
    TEST_ASSERT_EQUAL_STRING("[{\"v\":1},{\"v\":", g_fs["/tables/t.json"].c_str());
    TEST_ASSERT_TRUE(logged("unreadable"));
}
void test_full_flash_keeps_old_table() {
    g_fs["/tables/t.json"] = "[{\"v\":1}]";
    g_fsLimit = 5;
    append("{\\\"v\\\":2}");
    g_fsLimit = SIZE_MAX;
    TEST_ASSERT_EQUAL_STRING("[{\"v\":1}]", g_fs["/tables/t.json"].c_str());
    TEST_ASSERT_TRUE(logged("write failed"));
    TEST_ASSERT_EQUAL(0, g_fs.count("/tables/t.json.tmp"));
}

// --- flow files
void test_run_does_not_touch_flow_file() {
    const Str v1 = "{\"nodes\":[" + node("s", "start", "{\"mode\":\"manual\"}") + "," + node("d", "delay", "{\"ms\":100}") + "],\"connections\":[" + wire("s", "out", "d") + "]}";
    install(v1);
    cJSON* flow = readJsonFile("/flows/f.json");
    TEST_ASSERT_TRUE(runFlow(flow, "f"));
    g_onDelay = [] { g_fs["/flows/f.json"] = "EDITED"; };
    runTasks();
    TEST_ASSERT_EQUAL_STRING("EDITED", g_fs["/flows/f.json"].c_str());
    runFlow(flow, "f");
    g_onDelay = [] { g_fs.erase("/flows/f.json"); };
    runTasks();
    TEST_ASSERT_EQUAL(0, g_fs.count("/flows/f.json"));
    cJSON_Delete(flow);
}

// --- schedule
void test_period_runs_once_per_interval() {
    for (const char* anchor : {"start", "end"}) {
        install(scheduled(Str("\"schedType\":\"period\",\"interval\":60,\"anchor\":\"") + anchor + "\""));
        TEST_ASSERT_EQUAL_MESSAGE(0, tick(60), anchor);
        TEST_ASSERT_EQUAL_MESSAGE(3, tick(180), anchor);
        TEST_ASSERT_EQUAL_MESSAGE(0, g_fsWrites, "short periods must not wear the flash");
    }
}
void test_period_works_without_clock_and_does_not_block() {
    install(scheduled("\"schedType\":\"period\",\"interval\":60"));
    g_epoch = 0;
    int64_t before = g_us;
    checkAndRunSchedules();
    TEST_ASSERT_TRUE(g_us == before);
    TEST_ASSERT_EQUAL(2, tick(150));
    g_epoch = 1782000000;  // NTP arrives: no extra run
    TEST_ASSERT_EQUAL(0, tick(20));
}
void test_immediate_runs_at_boot_and_on_enable() {
    install(scheduled("\"schedType\":\"period\",\"interval\":60,\"immediate\":true"));
    TEST_ASSERT_EQUAL(1, tick(10));
    g_fs["/flows/f.json"] = "{\"nodes\":[]}";  // disabled
    rebuildWebhookCache();
    g_fs["/flows/f.json"] = scheduled("\"schedType\":\"period\",\"interval\":60,\"immediate\":true");
    rebuildWebhookCache();
    TEST_ASSERT_EQUAL(1, tick(10));
}
void test_saving_a_flow_keeps_its_timer() {
    install(scheduled("\"schedType\":\"period\",\"interval\":60"));
    TEST_ASSERT_EQUAL(1, tick(70));
    rebuildWebhookCache();
    TEST_ASSERT_EQUAL(0, tick(40));
    TEST_ASSERT_EQUAL(1, tick(20));
}
void test_long_period_survives_reboot() {
    install(scheduled("\"schedType\":\"period\",\"interval\":3600"));
    TEST_ASSERT_EQUAL(1, tick(3601));
    g_epoch += g_us / 1000000 + 1800;  // off for half an hour
    reboot();
    TEST_ASSERT_EQUAL(0, tick(1700));
    TEST_ASSERT_EQUAL(1, tick(200));
}
void test_no_overlapping_runs() {
    install(scheduled("\"schedType\":\"period\",\"interval\":10"));
    for (int i = 0; i < 60; i++) { checkAndRunSchedules(); g_us += 1000000; }
    TEST_ASSERT_EQUAL(1, (int)g_tasks.size());
    runTasks();
    TEST_ASSERT_EQUAL(1, tick(1));  // overdue, starts as soon as the first one ends
}
void test_cron_runs_once_a_minute() {
    install(scheduled("\"schedType\":\"cron\",\"cron\":\"*/5 * * * *\""));
    TEST_ASSERT_EQUAL(12, tick(3600));
    TEST_ASSERT_EQUAL(0, g_fsWrites);
    g_epoch = 0;
    g_us = 0;
    TEST_ASSERT_EQUAL_MESSAGE(0, tick(600), "cron must wait for NTP");
}
void test_bad_cron_is_reported() {
    g_events.clear();
    install(scheduled("\"schedType\":\"cron\",\"cron\":\"every day\""));
    TEST_ASSERT_TRUE(logged("bad cron"));
}

// --- webhooks
void test_webhook_routing() {
    initWebhookWorker();
    g_tasks.clear();
    install("{\"nodes\":[" + node("start_1", "start", "{\"mode\":\"webhook\",\"enabled\":true,\"path\":\"/my/hook/\"}") + "," + node("t", "transform", "{\"script\":\"SET v = {{start_1.json.v}}\"}") + "],\"connections\":[" + wire("start_1", "out", "t") + "]}");
    TEST_ASSERT_EQUAL(200, triggerWebhook("/webhook/my/hook", "{\"v\":7}"));
    TEST_ASSERT_EQUAL(200, triggerWebhook("/webhook/start_1/?a=b", ""));
    TEST_ASSERT_EQUAL(404, triggerWebhook("/webhook/other", ""));
    for (const char* uri : {"/", "/api/flow?name=f", "/api/wifi", "/webhook/../api/flow", "webhook/my/hook"})
        TEST_ASSERT_EQUAL_MESSAGE(404, triggerWebhook(uri, ""), uri);
    TEST_ASSERT_EQUAL(2, (int)webhookQueue.size());
    g_events.clear();
    processWebhookItem(webhookQueue[0]);
    TEST_ASSERT_EQUAL(1, executions("t"));
    ESP.heap = 20000;
    TEST_ASSERT_EQUAL(503, triggerWebhook("/webhook/my/hook", ""));
    ESP.heap = 200000;
}

// cJSON recurses: a deeply nested public webhook body must not reach it
void test_deep_json_is_refused() {
    TEST_ASSERT_NULL(cParse(Str(500, '[').append(Str(500, ']')).c_str()));
    cJSON* ok = cParse("[[[{\"a\":\"[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[\\\"[[\"}]]]");
    TEST_ASSERT_NOT_NULL(ok);
    cJSON_Delete(ok);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_deep_json_is_refused);
    RUN_TEST(test_http_status_equals_200);
    RUN_TEST(test_transform);
    RUN_TEST(test_every_event_is_valid_json);
    RUN_TEST(test_json_body_is_escaped);
    RUN_TEST(test_long_loop_completes);
    RUN_TEST(test_endless_flow_is_reported);
    RUN_TEST(test_broken_inner_loop_restarts_on_next_outer_pass);
    RUN_TEST(test_break_after_inner_loop_hits_outer);
    RUN_TEST(test_inner_body_can_continue_outer_loop);
    RUN_TEST(test_loop_array_nested_twice);
    RUN_TEST(test_append_to_table);
    RUN_TEST(test_unreadable_table_is_kept);
    RUN_TEST(test_full_flash_keeps_old_table);
    RUN_TEST(test_run_does_not_touch_flow_file);
    RUN_TEST(test_period_runs_once_per_interval);
    RUN_TEST(test_period_works_without_clock_and_does_not_block);
    RUN_TEST(test_immediate_runs_at_boot_and_on_enable);
    RUN_TEST(test_saving_a_flow_keeps_its_timer);
    RUN_TEST(test_long_period_survives_reboot);
    RUN_TEST(test_no_overlapping_runs);
    RUN_TEST(test_cron_runs_once_a_minute);
    RUN_TEST(test_bad_cron_is_reported);
    RUN_TEST(test_webhook_routing);
    return UNITY_END();
}
