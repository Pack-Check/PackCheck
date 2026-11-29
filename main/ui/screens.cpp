/* =========================================================
 * Module  : screens (ui)
 * Purpose : See screens.h.
 * ========================================================= */
#include "ui/screens.h"
#include "ui/gfx.h"
#include "ui/logo.h"

#include <cstdio>

using namespace gfx;
using ui::Model;

namespace {

// ---------------------------------------------------------
// SECTION: Palette (taken from the logo)
// ---------------------------------------------------------
constexpr uint16_t BG     = 0x0841;               // logo background
constexpr uint16_t CARD   = rgb(28, 28, 30);
constexpr uint16_t LINE   = rgb(48, 48, 52);
constexpr uint16_t TEXT   = rgb(245, 245, 245);
constexpr uint16_t MUTED  = rgb(140, 140, 145);
constexpr uint16_t GOLD   = rgb(205, 165, 106);
constexpr uint16_t GOLD_HI= rgb(230, 192, 128);
constexpr uint16_t GREEN  = rgb(52, 199, 89);
constexpr uint16_t AMBER  = rgb(255, 159, 10);
constexpr uint16_t RED    = rgb(255, 69, 58);

constexpr int CX = W / 2;

// ---------------------------------------------------------
// SECTION: Shared pieces
// ---------------------------------------------------------
// White = connected (has an IP). Any other state: dim + slash, so
// "no Wi-Fi" is obvious at a glance. The Home hint text tells which.
void wifi_icon(int cx, int base_y, ui::WifiView w)
{
    bool on = w == ui::WifiView::Connected;
    uint16_t c = on ? TEXT : LINE;
    fill_circle(cx, base_y - 1, 2, c);
    arc_up(cx, base_y + 1, 8, 2, c);
    arc_up(cx, base_y + 1, 13, 2, c);
    if (!on) line(cx - 8, base_y - 12, cx + 8, base_y + 2, 2,
                  w == ui::WifiView::WrongPassword ? AMBER : MUTED);
}

void battery_icon(int x, int y, int pct, bool low)
{
    uint16_t frame = TEXT;
    fill_round_rect(x, y, 26, 13, 3, frame);
    fill_round_rect(x + 2, y + 2, 22, 9, 2, BG);
    fill_round_rect(x + 27, y + 4, 2, 5, 1, frame);
    if (pct >= 0) {
        int w = (20 * pct + 50) / 100;
        if (w > 0) fill_rect(x + 3, y + 3, w, 7, low ? RED : GREEN);
    }
}

// Top bar on bellboy pages: name left, Wi-Fi + battery right.
void status_bar(const Model& m)
{
    text(14, 9, FONT_16, GOLD, "PackCheck");
    char b[16];
    if (m.battery_pct >= 0) snprintf(b, sizeof b, "%d%%", m.battery_pct);
    else                    snprintf(b, sizeof b, "--%%");
    battery_icon(W - 44, 12, m.battery_pct, m.battery_low);
    text_right(W - 50, 9, FONT_16, m.battery_low ? RED : TEXT, b);
    int bw = text_width(FONT_16, b);
    wifi_icon(W - 50 - bw - 18, 24, m.wifi);
    fill_rect(14, 38, W - 28, 1, LINE);
}

// Centred text, split into two lines at a space if too wide.
void text_wrap(int y, const Font& f, uint16_t c, const char* s)
{
    constexpr int MAX_W = W - 24;
    if (text_width(f, s) <= MAX_W) { text_center(CX, y, f, c, s); return; }
    char a[64];
    snprintf(a, sizeof a, "%s", s);
    int best = -1, len = 0;
    for (; a[len]; len++) {
        if (a[len] != ' ') continue;
        a[len] = 0;
        if (text_width(f, a) <= MAX_W) best = len;
        a[len] = ' ';
    }
    if (best < 0) { text_center(CX, y, f, c, s); return; }
    a[best] = 0;
    text_center(CX, y, f, c, a);
    text_center(CX, y + f.line_height, f, c, a + best + 1);
}

void card(int x, int y, int w, int h) { fill_round_rect(x, y, w, h, 12, CARD); }

// Card with a small label and a big value, both centred.
void value_card(int x, int y, int w, int h, const char* label, const char* value)
{
    card(x, y, w, h);
    text_center(x + w / 2, y + 12, FONT_16, MUTED, label);
    text_center(x + w / 2, y + 40, FONT_30, TEXT, value);
}

void pill(int cx, int y, int w, uint16_t fill, uint16_t fg, const char* s)
{
    fill_round_rect(cx - w / 2, y, w, 40, 20, fill);
    text_center(cx, y + 8, FONT_22, fg, s);
}

void check_mark(int cx, int cy, int r, uint16_t c)
{
    fill_circle(cx, cy, r, c);
    int s = r / 2;
    line(cx - s, cy, cx - s / 4, cy + s * 3 / 4, r / 5, BG);
    line(cx - s / 4, cy + s * 3 / 4, cx + s, cy - s / 2, r / 5, BG);
}

void alert_icon(int cx, int cy, uint16_t c)       // triangle with "!"
{
    fill_triangle(cx, cy - 30, cx - 34, cy + 28, cx + 34, cy + 28, c);
    line(cx, cy - 10, cx, cy + 8, 6, BG);
    fill_circle(cx, cy + 18, 3, BG);
}

// ---------------------------------------------------------
// SECTION: Pages
// ---------------------------------------------------------
void boot(const Model& m)
{
    image((W - LOGO_W) / 2, 40, LOGO_W, LOGO_H, LOGO_RGB565);
    text_center(CX, 262, FONT_16, MUTED, "Starting...");
    text_center(CX, 292, FONT_16, LINE, m.version);
}

void home(const Model& m)
{
    status_bar(m);

    text_center(CX, 66, FONT_16, MUTED, "FLOOR");
    char f[16];
    if (m.floor >= 0) snprintf(f, sizeof f, "%d", m.floor);
    else              snprintf(f, sizeof f, "-");
    text_center(CX, 70, FONT_DIGITS, GOLD_HI, f);

    switch (m.occ) {
        case ui::Occ::Loaded: pill(CX, 206, 176, GOLD, BG, "Bags on cart"); break;
        case ui::Occ::Empty:  pill(CX, 206, 176, CARD, TEXT, "Cart empty");  break;
        default:              pill(CX, 206, 176, CARD, MUTED, "Checking...");  break;
    }
    switch (m.wifi) {
        case ui::WifiView::Connected:     text_center(CX, 284, FONT_16, MUTED, "Waiting for a request");  break;
        case ui::WifiView::Connecting:    text_center(CX, 284, FONT_16, MUTED, "Connecting to Wi-Fi..."); break;
        case ui::WifiView::WrongPassword: text_center(CX, 284, FONT_16, AMBER, "Wi-Fi password wrong?");  break;
        default:                          text_center(CX, 284, FONT_16, MUTED, "Wi-Fi not set up");       break;
    }
}

void request(const Model& m)
{
    fill_rect(0, 0, W, 52, GOLD);
    text_center(CX, 14, FONT_22, BG, "NEW REQUEST");

    char f[16];
    snprintf(f, sizeof f, "%d", m.task.floor);
    value_card(14, 68, 102, 96, "FLOOR", f);
    value_card(124, 68, 102, 96, "ROOM", m.task.room);
    text_center(CX, 184, FONT_22, GOLD, m.task.type);

    fill_round_rect(14, 246, W - 28, 54, 14, GOLD);
    text_center(CX, 261, FONT_22, BG, "Press ACCEPT");
}

void task(const Model& m)
{
    status_bar(m);
    text_center(CX, 54, FONT_16, GOLD, "TASK IN PROGRESS");

    char f[16];
    snprintf(f, sizeof f, "%d", m.task.floor);
    value_card(14, 84, 102, 96, "FLOOR", f);
    value_card(124, 84, 102, 96, "ROOM", m.task.room);
    text_center(CX, 198, FONT_22, TEXT, m.task.type);

    switch (m.task_stage) {
        case 1:  pill(CX, 244, 196, GOLD, BG, "Deliver the bags");  break;
        default: pill(CX, 244, 196, CARD, TEXT, "Collect the bags"); break;
    }
}

void completed(const Model&)
{
    check_mark(CX, 130, 54, GREEN);
    text_center(CX, 208, FONT_30, TEXT, "Completed");
    text_center(CX, 252, FONT_16, MUTED, "Task finished, thank you");
}

void sensor_row(const Model& m, int i, int y, const char* name)
{
    card(14, y, W - 28, 74);
    text(28, y + 10, FONT_16, MUTED, name);

    char v[24];
    uint16_t c = TEXT;
    switch (m.sensor[i]) {
        case ui::SensorView::Down:     snprintf(v, sizeof v, "Not working"); c = RED;   break;
        case ui::SensorView::NoTarget: snprintf(v, sizeof v, "No target");   c = MUTED; break;
        case ui::SensorView::Waiting:  snprintf(v, sizeof v, "...");         c = MUTED; break;
        default:                       snprintf(v, sizeof v, "%d mm", m.mm[i]);          break;
    }
    text(28, y + 32, FONT_30, c, v);

    if (m.cal_valid) {
        char b[24];
        if (m.base_mm[i] < 0) snprintf(b, sizeof b, "empty: none");
        else                  snprintf(b, sizeof b, "empty: %d", m.base_mm[i]);
        text_right(W - 28, y + 10, FONT_16, MUTED, b);
    }
}

void calibration(const Model& m)
{
    text_center(CX, 12, FONT_22, GOLD, "CALIBRATION");
    sensor_row(m, 0, 48, "TOF1  far");
    sensor_row(m, 1, 130, "TOF2  near");

    int y = 216;
    if (m.cal_running) {
        text_center(CX, y, FONT_22, TEXT, "Keep cart still");
        fill_round_rect(24, y + 38, W - 48, 12, 6, CARD);
        int w = (W - 48) * m.cal_progress / 100;
        if (w > 12) fill_round_rect(24, y + 38, w, 12, 6, GOLD);
        char p[16];
        snprintf(p, sizeof p, "%d%%", m.cal_progress);
        text_center(CX, y + 58, FONT_16, MUTED, p);
        return;
    }
    if (m.cal_result == ui::CalResult::Failed) {
        text_center(CX, y, FONT_22, RED, "Calibration failed");
        text_wrap(y + 32, FONT_16, MUTED, m.cal_msg);
    } else if (m.cal_valid) {
        text_center(CX, y, FONT_22, GREEN,
                    m.cal_result == ui::CalResult::Ok ? "Calibrated!" : "Calibrated");
        const char* s = m.occ == ui::Occ::Loaded ? "Now: bags on cart" : "Now: cart empty";
        text_center(CX, y + 32, FONT_16, MUTED, s);
    } else {
        text_center(CX, y, FONT_22, AMBER, "Not calibrated");
        text_center(CX, y + 32, FONT_16, MUTED, "Empty the cart first");
    }
    text_center(CX, 296, FONT_16, TEXT, "Press CAL to calibrate");
}

void needs_calibration(const Model& m)
{
    alert_icon(CX, 96, AMBER);
    text_center(CX, 152, FONT_22, TEXT, "Calibration needed");
    text_center(CX, 186, FONT_16, MUTED,
                m.position_changed ? "Sensor position changed" : "Cart is not calibrated");
    card(14, 236, W - 28, 64);
    text_center(CX, 246, FONT_16, MUTED, "Technician:");
    text_center(CX, 270, FONT_16, TEXT, "Hold CAL PAGE for 2 s");
}

void sensor_fault(const Model& m)
{
    fill_circle(CX, 96, 36, RED);
    line(CX, 78, CX, 100, 7, BG);
    fill_circle(CX, 114, 4, BG);
    text_center(CX, 152, FONT_22, TEXT, "Sensor fault");
    text_wrap(186, FONT_16, MUTED, m.fault);
    text_center(CX, 270, FONT_16, MUTED, "Contact maintenance");
}

void wifi_setup(const Model& m)
{
    text_center(CX, 12, FONT_22, GOLD, "WI-FI SETUP");

    card(14, 50, W - 28, 112);
    text(28, 60, FONT_16, MUTED, "1. On the phone, join:");
    text_center(CX, 84, FONT_22, TEXT, m.setup_ap);
    char p[40];
    snprintf(p, sizeof p, "Password: %s", m.setup_pass);
    text_center(CX, 122, FONT_16, GOLD, p);

    card(14, 172, W - 28, 80);
    text(28, 182, FONT_16, MUTED, "2. The page opens itself,");
    text(28, 204, FONT_16, MUTED, "   or go to:");
    text_center(CX, 226, FONT_16, TEXT, "192.168.4.1");

    text_center(CX, 270, FONT_16, MUTED, "Hold WI-FI SETUP 2 s");
    text_center(CX, 290, FONT_16, MUTED, "to cancel");
}

} // namespace

namespace screens {

void draw(const Model& m)
{
    clear(BG);
    switch (m.page) {
        case ui::Page::Boot:             boot(m);              break;
        case ui::Page::Home:             home(m);              break;
        case ui::Page::Request:          request(m);           break;
        case ui::Page::Task:             task(m);              break;
        case ui::Page::Completed:        completed(m);         break;
        case ui::Page::Calibration:      calibration(m);       break;
        case ui::Page::NeedsCalibration: needs_calibration(m); break;
        case ui::Page::SensorFault:      sensor_fault(m);      break;
        case ui::Page::WifiSetup:        wifi_setup(m);        break;
    }
}

} // namespace screens
