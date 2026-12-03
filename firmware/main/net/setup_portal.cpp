/* =========================================================
 * Module  : setup_portal (net)
 * Purpose : See setup_portal.h.
 * ========================================================= */
#include "net/setup_portal.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include "esp_http_server.h"
#include "lwip/sockets.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char* TAG = "portal";

namespace {

// ---------------------------------------------------------
// SECTION: State
// ---------------------------------------------------------
httpd_handle_t s_http = nullptr;
portal::Network s_list[portal::MAX_NETWORKS];
int  s_count = 0;
char s_cart[24] = "";

portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
bool s_saved = false;
char s_saved_ssid[33];
char s_saved_pass[65];

std::atomic<bool> s_dns_run{false};
std::atomic<bool> s_dns_alive{false};

// ---------------------------------------------------------
// SECTION: Small helpers
// ---------------------------------------------------------
// HTML-escape into out (always terminated).
void esc(const char* in, char* out, size_t n)
{
    size_t o = 0;
    for (; *in && o + 7 < n; in++) {
        const char* r = nullptr;
        switch (*in) {
            case '&': r = "&amp;";  break;
            case '<': r = "&lt;";   break;
            case '>': r = "&gt;";   break;
            case '"': r = "&quot;"; break;
            case '\'': r = "&#39;"; break;
        }
        if (r) { size_t l = strlen(r); memcpy(out + o, r, l); o += l; }
        else   out[o++] = *in;
    }
    out[o] = 0;
}

int hexv(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Find "key=" in an urlencoded body and decode its value.
bool form_value(const char* body, const char* key, char* out, size_t n)
{
    size_t kl = strlen(key);
    const char* p = body;
    while (p && *p) {
        if (strncmp(p, key, kl) == 0 && p[kl] == '=') {
            p += kl + 1;
            size_t o = 0;
            while (*p && *p != '&' && o + 1 < n) {
                if (*p == '+') { out[o++] = ' '; p++; }
                else if (*p == '%' && hexv(p[1]) >= 0 && hexv(p[2]) >= 0) {
                    out[o++] = char(hexv(p[1]) * 16 + hexv(p[2])); p += 3;
                } else out[o++] = *p++;
            }
            out[o] = 0;
            return true;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
    out[0] = 0;
    return false;
}

// ---------------------------------------------------------
// SECTION: Page
// ---------------------------------------------------------
const char* HEAD =
    "<!doctype html><html><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>PackCheck Wi-Fi</title><style>"
    "body{font-family:system-ui,sans-serif;background:#0b0b0b;color:#eee;margin:0;padding:24px;max-width:480px}"
    "h1{color:#cda56a;font-size:22px;margin:0 0 4px}p{color:#999;margin:0 0 20px;font-size:14px}"
    "label{display:block;margin:18px 0 6px;color:#aaa;font-size:14px}"
    "select,input{width:100%;padding:12px;font-size:16px;border-radius:10px;border:1px solid #333;"
    "background:#1c1c1e;color:#eee;box-sizing:border-box}"
    "button{margin-top:26px;width:100%;padding:14px;font-size:17px;border:0;border-radius:12px;"
    "background:#cda56a;color:#111;font-weight:600}"
    "</style></head><body>";

esp_err_t page_root(httpd_req_t* req)
{
    char buf[512], e[200];
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_send_chunk(req, HEAD, HTTPD_RESP_USE_STRLEN);
    esc(s_cart, e, sizeof e);
    snprintf(buf, sizeof buf, "<h1>Wi-Fi setup</h1><p>Cart %s</p>"
             "<form method=post action=/save><label>Network</label><select name=ssid>", e);
    httpd_resp_send_chunk(req, buf, HTTPD_RESP_USE_STRLEN);

    for (int i = 0; i < s_count; i++) {
        int bars = s_list[i].rssi > -55 ? 4 : s_list[i].rssi > -67 ? 3 : s_list[i].rssi > -78 ? 2 : 1;
        esc(s_list[i].ssid, e, sizeof e);
        snprintf(buf, sizeof buf, "<option value=\"%s\">%s  %s%s</option>",
                 e, e, &"\xe2\x97\x8f\xe2\x97\x8f\xe2\x97\x8f\xe2\x97\x8f"[(4 - bars) * 3],
                 s_list[i].secure ? "" : "  (open)");
        httpd_resp_send_chunk(req, buf, HTTPD_RESP_USE_STRLEN);
    }
    if (s_count == 0) httpd_resp_send_chunk(req, "<option value=''>No networks found</option>", HTTPD_RESP_USE_STRLEN);

    httpd_resp_send_chunk(req,
        "</select><label>Or type the network name (hidden network)</label>"
        "<input name=manual maxlength=32 autocapitalize=none autocomplete=off>"
        "<label>Password</label>"
        "<input id=p name=pass type=password maxlength=63 autocapitalize=none autocorrect=off "
        "autocomplete=off spellcheck=false>"
        "<label style='display:flex;align-items:center;gap:8px;margin-top:10px'>"
        "<input type=checkbox style='width:auto' onclick=\"p.type=this.checked?'text':'password'\">"
        "Show password</label>"
        "<button>Save and connect</button></form></body></html>", HTTPD_RESP_USE_STRLEN);
    return httpd_resp_send_chunk(req, nullptr, 0);
}

esp_err_t reply(httpd_req_t* req, const char* title, const char* text)
{
    char buf[400];
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send_chunk(req, HEAD, HTTPD_RESP_USE_STRLEN);
    snprintf(buf, sizeof buf, "<h1>%s</h1><p>%s</p></body></html>", title, text);
    httpd_resp_send_chunk(req, buf, HTTPD_RESP_USE_STRLEN);
    return httpd_resp_send_chunk(req, nullptr, 0);
}

esp_err_t page_save(httpd_req_t* req)
{
    char body[512];
    int len = req->content_len < sizeof body - 1 ? req->content_len : sizeof body - 1;
    int got = 0;
    while (got < len) {
        int r = httpd_req_recv(req, body + got, len - got);
        if (r <= 0) return ESP_FAIL;
        got += r;
    }
    body[got] = 0;

    char ssid[33], manual[33], pass[65];
    form_value(body, "ssid", ssid, sizeof ssid);
    form_value(body, "manual", manual, sizeof manual);
    form_value(body, "pass", pass, sizeof pass);
    if (manual[0]) snprintf(ssid, sizeof ssid, "%s", manual);

    size_t pl = strlen(pass);
    if (!ssid[0]) return reply(req, "Missing network", "Pick a network or type its name. <a href=/>Back</a>");
    if (pl != 0 && (pl < 8 || pl > 63))
        return reply(req, "Password length", "Wi-Fi passwords are 8 to 63 characters. <a href=/>Back</a>");

    portENTER_CRITICAL(&s_mux);
    strlcpy(s_saved_ssid, ssid, sizeof s_saved_ssid);
    strlcpy(s_saved_pass, pass, sizeof s_saved_pass);
    s_saved = true;
    portEXIT_CRITICAL(&s_mux);

    char e[120], msg[320];
    esc(ssid, e, sizeof e);
    snprintf(msg, sizeof msg, "PackCheck is connecting to <b>%s</b>. "
             "This hotspot closes now; check the Wi-Fi icon on the cart.", e);
    ESP_LOGI(TAG, "Network submitted: \"%s\"", ssid);
    return reply(req, "Saved", msg);
}

// Any other address (phone connectivity checks) -> our page.
esp_err_t redirect(httpd_req_t* req)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    return httpd_resp_send(req, nullptr, 0);
}

// ---------------------------------------------------------
// SECTION: Captive DNS (answers every name with 192.168.4.1)
// ---------------------------------------------------------
void dns_task(void*)
{
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(53);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    timeval tv = { 0, 300000 };                       // check stop flag 3x/s
    if (s < 0 || bind(s, (sockaddr*)&addr, sizeof addr) < 0) {
        ESP_LOGE(TAG, "DNS socket failed");
        if (s >= 0) close(s);
        s_dns_alive = false;
        vTaskDelete(nullptr);
    }
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);

    uint8_t pkt[512];
    while (s_dns_run) {
        sockaddr_in from;
        socklen_t fl = sizeof from;
        int n = recvfrom(s, pkt, sizeof pkt - 16, 0, (sockaddr*)&from, &fl);
        if (n < 12) continue;
        if ((pkt[2] & 0x80) || pkt[4] != 0 || pkt[5] != 1) continue;   // only 1-question queries

        int p = 12;                                      // skip the name
        while (p < n && pkt[p] != 0) p += pkt[p] + 1;
        p += 5;                                          // zero byte + type + class
        if (p > n) continue;
        bool type_a = pkt[p - 4] == 0 && pkt[p - 3] == 1;

        pkt[2] = 0x81; pkt[3] = 0x80;                    // response, no error
        pkt[6] = 0; pkt[7] = type_a ? 1 : 0;             // answers
        pkt[8] = pkt[9] = pkt[10] = pkt[11] = 0;
        if (type_a) {
            const uint8_t ans[] = { 0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, 192, 168, 4, 1 };
            memcpy(pkt + p, ans, sizeof ans);
            p += sizeof ans;
        }
        sendto(s, pkt, p, 0, (sockaddr*)&from, fl);
    }
    close(s);
    s_dns_alive = false;
    vTaskDelete(nullptr);
}

} // namespace

namespace portal {

// ---------------------------------------------------------
// SECTION: Start / stop
// ---------------------------------------------------------
bool start(const char* cart_name, const Network* list, int count)
{
    stop();
    snprintf(s_cart, sizeof s_cart, "%s", cart_name);
    s_count = count < MAX_NETWORKS ? count : MAX_NETWORKS;
    memcpy(s_list, list, sizeof(Network) * s_count);
    portENTER_CRITICAL(&s_mux);
    s_saved = false;
    portEXIT_CRITICAL(&s_mux);

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.uri_match_fn     = httpd_uri_match_wildcard;
    cfg.lru_purge_enable = true;
    cfg.stack_size       = 6144;
    if (httpd_start(&s_http, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "Web server failed to start");
        return false;
    }
    // Order matters: exact pages first, the catch-all redirect last.
    auto add = [](const char* uri, httpd_method_t method, esp_err_t (*fn)(httpd_req_t*)) {
        httpd_uri_t u = {};
        u.uri = uri;
        u.method = method;
        u.handler = fn;
        httpd_register_uri_handler(s_http, &u);
    };
    add("/",     HTTP_GET,  page_root);
    add("/save", HTTP_POST, page_save);
    add("/*",    HTTP_GET,  redirect);

    s_dns_run = true;
    s_dns_alive = true;
    if (xTaskCreatePinnedToCore(dns_task, "dns", 3072, nullptr, 5, nullptr, 0) != pdPASS) {
        s_dns_run = s_dns_alive = false;
        ESP_LOGW(TAG, "DNS task failed: open http://192.168.4.1 by hand");
    }
    ESP_LOGI(TAG, "Setup page running");
    return true;
}

void stop()
{
    if (s_http) {
        httpd_stop(s_http);
        s_http = nullptr;
    }
    s_dns_run = false;
    for (int i = 0; i < 20 && s_dns_alive; i++) vTaskDelay(pdMS_TO_TICKS(50));
}

bool take_saved(char* ssid, size_t ssid_len, char* pass, size_t pass_len)
{
    bool got = false;
    portENTER_CRITICAL(&s_mux);
    if (s_saved) {
        strlcpy(ssid, s_saved_ssid, ssid_len);
        strlcpy(pass, s_saved_pass, pass_len);
        s_saved = false;
        got = true;
    }
    portEXIT_CRITICAL(&s_mux);
    return got;
}

} // namespace portal
