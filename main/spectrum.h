// Спектр звуку: скільки низьких, середніх і високих частот чути зараз. Без заліза.
#pragma once
#include <stdint.h>

#define SPEC_N     512   // точок у перетворенні Фур'є, степінь двійки
#define SPEC_BANDS 8     // найбільше смуг

typedef struct { float floor[SPEC_BANDS], peak[SPEC_BANDS]; int frames; } agc_t;

void spec_fft(float *re, float *im);  // на місці, SPEC_N точок
// Смуги від басів до високих. x: SPEC_N відліків -1..1, зіпсуються. out: середня амплітуда.
void spec_bands(float *x, int rate_hz, int bands, float *out);
// Автопідсилення: тиша дає 0, найгучніше за останні секунди дає 1.
void agc_feed(agc_t *a, const float *in, int bands, float quiet, float *out);
