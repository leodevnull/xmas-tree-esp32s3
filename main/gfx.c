#include "gfx.h"

#include <stdio.h>
#include <string.h>

#include "font.h"

uint8_t gfx_buf[SCR_W * SCR_H / 8];

void gfx_clear(void) { memset(gfx_buf, 0, sizeof(gfx_buf)); }

// Один байт буфера SSD1306 це 8 пікселів по вертикалі, молодший біт зверху.
void gfx_pixel(int x, int y, bool on)
{
    if (x < 0 || x >= SCR_W || y < 0 || y >= SCR_H) return;
    uint8_t *b = &gfx_buf[(y / 8) * SCR_W + x];
    uint8_t mask = 1u << (y % 8);
    *b = on ? (*b | mask) : (*b & ~mask);
}

bool gfx_get(int x, int y)
{
    if (x < 0 || x >= SCR_W || y < 0 || y >= SCR_H) return false;
    return gfx_buf[(y / 8) * SCR_W + x] & (1u << (y % 8));
}

void gfx_hline(int x0, int x1, int y, bool on)
{
    for (int x = x0; x <= x1; x++) gfx_pixel(x, y, on);
}

void gfx_rect(int x, int y, int w, int h, bool on)
{
    for (int i = 0; i < h; i++) gfx_hline(x, x + w - 1, y + i, on);
}

void gfx_frame(int x, int y, int w, int h)
{
    gfx_hline(x, x + w - 1, y, true);
    gfx_hline(x, x + w - 1, y + h - 1, true);
    for (int i = 0; i < h; i++) {
        gfx_pixel(x, y + i, true);
        gfx_pixel(x + w - 1, y + i, true);
    }
}

// Читає один символ UTF-8 і повертає його номер у FONT6X10.
static int next_glyph(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s;
    uint32_t cp = p[0];
    if (cp < 0x80) {
        *s += 1;
    } else if ((cp & 0xE0) == 0xC0 && p[1]) {  // кирилиця займає 2 байти
        cp = ((cp & 0x1F) << 6) | (p[1] & 0x3F);
        *s += 2;
    } else {
        *s += 1;
        cp = '?';
    }
    if (cp >= 32 && cp < 127) return cp - 32;
    if (cp >= 0x410 && cp <= 0x44F) return 95 + cp - 0x410;
    static const uint16_t extra[] = {0x406, 0x456, 0x407, 0x457, 0x404, 0x454, 0x490, 0x491};
    for (int i = 0; i < 8; i++)
        if (cp == extra[i]) return 95 + 64 + i;
    return '?' - 32;
}

const uint8_t *gfx_glyph(const char **s) { return FONT6X10[next_glyph(s)]; }

int gfx_text_width(const char *s)
{
    int n = 0;
    while (*s) { next_glyph(&s); n++; }
    return n * 6;
}

void gfx_text(int x, int y, const char *s)
{
    while (*s) {
        const uint8_t *g = FONT6X10[next_glyph(&s)];
        for (int r = 0; r < 10; r++)
            for (int c = 0; c < 6; c++)
                if (g[r] & (0x20 >> c)) gfx_pixel(x + c, y + r, true);
        x += 6;
    }
}

void gfx_text_center(int cx, int y, const char *s) { gfx_text(cx - gfx_text_width(s) / 2, y, s); }

static void big_glyph(int x, int y, int idx, int scale)
{
    for (int r = 0; r < 20; r++)
        for (int c = 0; c < 10; c++)
            if (FONT10X20[idx][r] & (0x200 >> c)) gfx_rect(x + c * scale, y + r * scale, scale, scale, true);
}

void gfx_big(int x, int y, const char *s)
{
    for (; *s; s++, x += 10) {
        if (*s >= '0' && *s <= '9') big_glyph(x, y, *s - '0', 1);
        else if (*s == ':') big_glyph(x, y, 10, 1);
    }
}

void gfx_huge(int cx, int y, int number, int scale)
{
    char t[12];
    int n = snprintf(t, sizeof(t), "%d", number);
    int x = cx - n * 10 * scale / 2;
    for (int i = 0; i < n; i++, x += 10 * scale)
        if (t[i] >= '0' && t[i] <= '9') big_glyph(x, y, t[i] - '0', scale);
}
