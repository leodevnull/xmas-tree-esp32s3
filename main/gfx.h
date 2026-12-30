// Малювання в пам'яті: кадр 128×64, 1 біт на піксель, формат сторінок SSD1306.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SCR_W 128
#define SCR_H 64

extern uint8_t gfx_buf[SCR_W * SCR_H / 8];

void gfx_clear(void);
void gfx_pixel(int x, int y, bool on);
bool gfx_get(int x, int y);
void gfx_hline(int x0, int x1, int y, bool on);
void gfx_rect(int x, int y, int w, int h, bool on);        // залитий
void gfx_frame(int x, int y, int w, int h);                // лише контур
const uint8_t *gfx_glyph(const char **utf8);              // 10 рядків наступної літери, біт 5 ліворуч
int  gfx_text_width(const char *utf8);                     // у пікселях
void gfx_text(int x, int y, const char *utf8);             // 6×10, ASCII + українська
void gfx_text_center(int cx, int y, const char *utf8);
void gfx_big(int x, int y, const char *digits);            // 10×20, лише 0-9 і ':'
void gfx_huge(int cx, int y, int number, int scale);       // збільшені цифри, по центру
