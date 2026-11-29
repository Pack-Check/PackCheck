/* =========================================================
 * Module  : gfx (ui)
 * Purpose : See gfx.h.
 * ========================================================= */
#include "ui/gfx.h"
#include "drivers/ili9341.h"

#include <cmath>
#include <cstring>
#include <algorithm>
#include "esp_heap_caps.h"
#include "esp_log.h"

static const char* TAG = "gfx";

namespace {

constexpr int BAND = 16;                       // lines per flush band
static_assert(gfx::W * BAND * 2 <= ili9341::MAX_WRITE_BYTES, "band too big");

uint16_t* s_fb    = nullptr;   // what we draw      (PSRAM)
uint16_t* s_shown = nullptr;   // what panel shows  (PSRAM)
uint16_t* s_dma   = nullptr;   // one band, swapped (internal, DMA)
bool      s_all_dirty = true;
int       s_last_bytes = 0;

// ---------------------------------------------------------
// SECTION: Pixel helpers
// ---------------------------------------------------------
inline bool inside(int x, int y) { return x >= 0 && y >= 0 && x < gfx::W && y < gfx::H; }

// Fast x/255 for x in 0..65025 (exact), avoids a division per channel.
inline int div255(int x) { return (x + 1 + (x >> 8)) >> 8; }

inline uint16_t blend(uint16_t bg, uint16_t fg, int a)   // a = 0..255
{
    if (a >= 255) return fg;
    if (a <= 0)   return bg;
    int na = 255 - a;
    int r = div255((fg >> 11) * a + (bg >> 11) * na);
    int g = div255(((fg >> 5) & 63) * a + ((bg >> 5) & 63) * na);
    int b = div255((fg & 31) * a + (bg & 31) * na);
    return uint16_t((r << 11) | (g << 5) | b);
}

inline void plot(int x, int y, uint16_t c, int a = 255)
{
    if (!inside(x, y)) return;
    uint16_t& p = s_fb[y * gfx::W + x];
    p = blend(p, c, a);
}

// Coverage (0..255) for a pixel whose centre is d pixels inside an edge.
inline int cover(float d)
{
    if (d >= 0.5f)  return 255;
    if (d <= -0.5f) return 0;
    return int((d + 0.5f) * 255.0f);
}

// Draw any shape given by a signed distance (positive = inside).
template <typename Fn>
void shape(int x0, int y0, int x1, int y1, uint16_t c, Fn dist)
{
    x0 = std::max(x0, 0); y0 = std::max(y0, 0);
    x1 = std::min(x1, gfx::W - 1); y1 = std::min(y1, gfx::H - 1);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int a = cover(dist(x + 0.5f, y + 0.5f));
            if (a) plot(x, y, c, a);
        }
}

const Glyph* glyph(const Font& f, char ch)
{
    int i = uint8_t(ch) - f.first;
    if (i < 0 || i >= f.count) return nullptr;
    return &f.glyphs[i];
}

} // namespace

namespace gfx {

bool init()
{
    s_fb    = static_cast<uint16_t*>(heap_caps_calloc(W * H, 2, MALLOC_CAP_SPIRAM));
    s_shown = static_cast<uint16_t*>(heap_caps_calloc(W * H, 2, MALLOC_CAP_SPIRAM));
    s_dma   = static_cast<uint16_t*>(heap_caps_malloc(W * BAND * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (!s_fb || !s_shown || !s_dma) {
        ESP_LOGE(TAG, "Out of memory for frame buffers");
        return false;
    }
    return true;
}

void invalidate() { s_all_dirty = true; }

// ---------------------------------------------------------
// SECTION: Flush (send only changed bands)
// ---------------------------------------------------------
int last_flush_bytes() { return s_last_bytes; }

bool flush()
{
    if (!s_fb) return false;
    s_last_bytes = 0;
    for (int y0 = 0; y0 < H; y0 += BAND) {
        int rows = std::min(BAND, H - y0);
        int lo = W, hi = -1;                          // changed columns
        for (int y = y0; y < y0 + rows; y++) {
            const uint16_t* a = s_fb + y * W;
            const uint16_t* b = s_shown + y * W;
            if (!s_all_dirty && memcmp(a, b, W * 2) == 0) continue;
            for (int x = 0; x < W; x++)
                if (s_all_dirty || a[x] != b[x]) { lo = std::min(lo, x); hi = std::max(hi, x); }
        }
        if (hi < 0) continue;

        int w = hi - lo + 1;
        uint16_t* out = s_dma;
        for (int y = y0; y < y0 + rows; y++) {
            const uint16_t* src = s_fb + y * W + lo;
            for (int x = 0; x < w; x++) *out++ = uint16_t((src[x] >> 8) | (src[x] << 8));
            memcpy(s_shown + y * W + lo, src, w * 2);
        }
        s_last_bytes += w * rows * 2;
        if (!ili9341::write_area(lo, y0, w, rows, s_dma)) {
            s_all_dirty = true;
            return false;
        }
    }
    s_all_dirty = false;
    return true;
}

// ---------------------------------------------------------
// SECTION: Shapes
// ---------------------------------------------------------
void clear(uint16_t c)
{
    // Two pixels per write (the buffer lives in PSRAM: fewer accesses)
    uint32_t c2 = (uint32_t(c) << 16) | c;
    uint32_t* p = reinterpret_cast<uint32_t*>(s_fb);
    for (int i = 0; i < W * H / 2; i++) p[i] = c2;
}

void fill_rect(int x, int y, int w, int h, uint16_t c)
{
    int x1 = std::min(x + w, W), y1 = std::min(y + h, H);
    x = std::max(x, 0); y = std::max(y, 0);
    for (int yy = y; yy < y1; yy++)
        for (int xx = x; xx < x1; xx++) s_fb[yy * W + xx] = c;
}

void fill_round_rect(int x, int y, int w, int h, int r, uint16_t c)
{
    r = std::min(r, std::min(w, h) / 2);
    if (r <= 0) { fill_rect(x, y, w, h, c); return; }

    // Straight parts: plain fills (edges are on whole pixels, no smoothing needed)
    fill_rect(x + r, y, w - 2 * r, h, c);            // middle column, full height
    fill_rect(x, y + r, r, h - 2 * r, c);            // left strip
    fill_rect(x + w - r, y + r, r, h - 2 * r, c);    // right strip

    // Only the four corners get the smooth (anti-aliased) edge
    auto corner = [&](int bx, int by, float cx, float cy) {
        shape(bx, by, bx + r - 1, by + r - 1, c, [=](float px, float py) {
            return r - std::hypot(px - cx, py - cy);
        });
    };
    corner(x,         y,         x + r,     y + r);
    corner(x + w - r, y,         x + w - r, y + r);
    corner(x,         y + h - r, x + r,     y + h - r);
    corner(x + w - r, y + h - r, x + w - r, y + h - r);
}

void fill_circle(int cx, int cy, int r, uint16_t c)
{
    shape(cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1, c, [=](float px, float py) {
        return r - std::hypot(px - cx, py - cy);
    });
}

void ring(int cx, int cy, int r, int t, uint16_t c)
{
    shape(cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1, c, [=](float px, float py) {
        float d = std::hypot(px - cx, py - cy);
        return std::min(r - d, d - (r - t));
    });
}

void arc_up(int cx, int cy, int r, int t, uint16_t c)
{
    shape(cx - r - 1, cy - r - 1, cx + r + 1, cy + 1, c, [=](float px, float py) {
        float dx = px - cx, dy = py - cy;
        if (dy > 0 || std::fabs(dx) > -dy) return -1.0f;   // outside +/-45 deg
        float d = std::hypot(dx, dy);
        return std::min(r - d, d - (r - t));
    });
}

void line(int x0, int y0, int x1, int y1, int width, uint16_t c)
{
    float hw = width / 2.0f;
    float vx = float(x1 - x0), vy = float(y1 - y0);
    float len2 = std::max(vx * vx + vy * vy, 1e-6f);
    shape(std::min(x0, x1) - width, std::min(y0, y1) - width,
          std::max(x0, x1) + width, std::max(y0, y1) + width, c,
          [=](float px, float py) {
              float t = ((px - x0) * vx + (py - y0) * vy) / len2;
              t = std::clamp(t, 0.0f, 1.0f);              // round caps
              return hw - std::hypot(px - (x0 + t * vx), py - (y0 + t * vy));
          });
}

void fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c)
{
    auto edge = [](float ax, float ay, float bx, float by, float px, float py) {
        float ex = bx - ax, ey = by - ay;
        return ((px - ax) * ey - (py - ay) * ex) / std::sqrt(ex * ex + ey * ey);
    };
    float area = float(x1 - x0) * (y2 - y0) - float(y1 - y0) * (x2 - x0);
    float s = area > 0 ? -1.0f : 1.0f;                     // inside = positive
    shape(std::min({x0, x1, x2}) - 1, std::min({y0, y1, y2}) - 1,
          std::max({x0, x1, x2}) + 1, std::max({y0, y1, y2}) + 1, c,
          [=](float px, float py) {
              return std::min({s * edge(x0, y0, x1, y1, px, py),
                               s * edge(x1, y1, x2, y2, px, py),
                               s * edge(x2, y2, x0, y0, px, py)});
          });
}

void image(int x, int y, int w, int h, const uint16_t* px)
{
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++)
            if (inside(x + xx, y + yy)) s_fb[(y + yy) * W + x + xx] = px[yy * w + xx];
}

// ---------------------------------------------------------
// SECTION: Text
// ---------------------------------------------------------
int text_width(const Font& f, const char* s)
{
    int w = 0;
    for (; *s; s++) {
        const Glyph* g = glyph(f, *s);
        if (g) w += g->advance;
    }
    return w;
}

void text(int x, int y, const Font& f, uint16_t c, const char* s)
{
    int base = y + f.ascent;
    for (; *s; s++) {
        const Glyph* g = glyph(f, *s);
        if (!g) continue;
        const uint8_t* bits = f.bitmap + g->offset;
        int gx = x + g->x_off, gy = base + g->y_off;
        for (int i = 0; i < g->w * g->h; i++) {
            uint8_t v = (i & 1) ? (bits[i >> 1] & 0x0F) : (bits[i >> 1] >> 4);
            if (v) plot(gx + i % g->w, gy + i / g->w, c, v * 17);
        }
        x += g->advance;
    }
}

void text_center(int cx, int y, const Font& f, uint16_t c, const char* s)
{
    text(cx - text_width(f, s) / 2, y, f, c, s);
}

void text_right(int right, int y, const Font& f, uint16_t c, const char* s)
{
    text(right - text_width(f, s), y, f, c, s);
}

} // namespace gfx
