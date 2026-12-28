// Byte-level checks of the tunnel client against the VLGR protocol
#include <unity.h>
#include "test_common.h"
#include "vlgr_client.h"

typedef std::string Str;

Str be(uint64_t v, int n) { Str s; putBE(s, v, n); return s; }
Str frame(int type, uint64_t tunnel, uint64_t req, const Str& payload) { return be(type, 1) + be(tunnel, 8) + be(req, 8) + be(payload.size(), 4) + payload; }
Str text(const Str& s) { return be(s.size(), 2) + s; }
Str request(const Str& path, const Str& body) {
    // One header with two values, like Go's http.Header
    return text("POST") + text(path) + be(1, 4) + text("Accept") + be(2, 4) + text("a") + text("b") + be(body.size(), 4) + body;
}
int status(const Str& f) { return ((uint8_t)f[21] << 8) | (uint8_t)f[22]; }
void same(const Str& want, const Str& got) {
    TEST_ASSERT_EQUAL(want.size(), got.size());
    TEST_ASSERT_EQUAL_MEMORY(want.data(), got.data(), want.size());
}

void start() {
    tunnelEnabled = true;
    tunnelReload = true;
    vlgrStep();
    vlgrWS.sent.clear();
    vlgrWS.connectNow();
}

void test_handshake() {
    tunnelToken = "secret";
    tunnelSubdomain = "esp";
    start();
    TEST_ASSERT_EQUAL_STRING("/_tunnel", vlgrWS.url.c_str());
    TEST_ASSERT_TRUE(vlgrWS.ssl);
    TEST_ASSERT_EQUAL(1, vlgrWS.sent.size());
    same(frame(0x01, 0, 0, text("secret")), vlgrWS.sent[0]);
    vlgrWS.receive(frame(0x02, 0, 0, text("2.3")));
    same(frame(0x04, 0, 0, be(80, 2) + be(3, 1) + "esp"), vlgrWS.sent[1]);
    vlgrWS.receive(frame(0x05, 7, 0, be(15, 1) + "esp.example.com" + be(7, 8)));
    TEST_ASSERT_EQUAL_STRING("esp.example.com", tunnelUrl.c_str());
    vlgrWS.disconnect();
    TEST_ASSERT_EQUAL_STRING("", tunnelUrl.c_str());
}

void test_webhook_and_nothing_else() {
    initWebhookWorker();
    webhookEndpoints.push_back({"f", "start_1", "hook"});
    start();
    vlgrWS.receive(frame(0x07, 7, 99, request("/webhook/hook?x=1", "{\"v\":1}")));
    same(frame(0x08, 7, 99, be(200, 2) + be(0, 4) + be(2, 4) + "OK"), vlgrWS.sent.back());
    TEST_ASSERT_EQUAL(1, webhookQueue.size());
    TEST_ASSERT_EQUAL_STRING("{\"v\":1}", webhookQueue[0].body.c_str());
    for (const char* p : {"/", "/api/flow?name=f", "/api/wifi", "/webhook/../api/wifi"}) {
        vlgrWS.receive(frame(0x07, 7, 1, request(p, "{}")));
        TEST_ASSERT_EQUAL_MESSAGE(404, status(vlgrWS.sent.back()), p);
    }
    TEST_ASSERT_EQUAL(1, webhookQueue.size());
}

void test_malformed_frames_are_safe() {
    start();
    Str good = frame(0x07, 7, 1, request("/webhook/hook", "body"));
    size_t queued = webhookQueue.size();
    // Cut the payload at every length but keep the header consistent
    Str payload = good.substr(21);
    for (size_t n = 0; n < payload.size(); n++) {
        vlgrWS.receive(frame(0x07, 7, 1, payload.substr(0, n)));
        TEST_ASSERT_EQUAL(400, status(vlgrWS.sent.back()));
    }
    size_t replies = vlgrWS.sent.size();
    for (size_t n = 0; n < good.size(); n++) vlgrWS.receive(good.substr(0, n));  // header promises more than arrived
    TEST_ASSERT_EQUAL(replies, vlgrWS.sent.size());
    vlgrWS.receive(frame(0x07, 7, 1, text("POST") + text("/webhook/hook") + be(0xFFFFFFFF, 4)));
    TEST_ASSERT_EQUAL(400, status(vlgrWS.sent.back()));
    vlgrWS.receive(frame(0x07, 7, 1, text("POST") + text("/webhook/hook") + be(0, 4) + be(0xFFFFFFFF, 4)));
    TEST_ASSERT_EQUAL(413, status(vlgrWS.sent.back()));
    TEST_ASSERT_EQUAL(queued, webhookQueue.size());
}

void test_rejected_token_disconnects() {
    start();
    vlgrWS.receive(frame(0x03, 0, 0, "invalid token"));
    TEST_ASSERT_TRUE(vlgrWS.online);  // not from inside the callback
    vlgrStep();
    TEST_ASSERT_FALSE(vlgrWS.online);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_handshake);
    RUN_TEST(test_webhook_and_nothing_else);
    RUN_TEST(test_malformed_frames_are_safe);
    RUN_TEST(test_rejected_token_disconnects);
    return UNITY_END();
}
