#include "spectrum.h"

#include <math.h>
#include <string.h>

#define PI2 6.2831853f

void spec_fft(float *re, float *im)
{
    for (int i = 1, j = 0; i < SPEC_N; i++) {  // перестановка з оберненим порядком бітів
        int bit = SPEC_N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (int len = 2; len <= SPEC_N; len <<= 1) {
        float wr = cosf(PI2 / len), wi = -sinf(PI2 / len);
        for (int s = 0; s < SPEC_N; s += len) {
            float cr = 1, ci = 0;
            for (int k = s; k < s + len / 2; k++) {
                int m = k + len / 2;
                float tr = re[m] * cr - im[m] * ci, ti = re[m] * ci + im[m] * cr;
                re[m] = re[k] - tr;
                im[m] = im[k] - ti;
                re[k] += tr;
                im[k] += ti;
                float n = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = n;
            }
        }
    }
}

void spec_bands(float *x, int rate_hz, int bands, float *out)
{
    static float im[SPEC_N];
    memset(im, 0, sizeof(im));
    float mean = 0;
    for (int i = 0; i < SPEC_N; i++) mean += x[i] / SPEC_N;
    for (int i = 0; i < SPEC_N; i++)  // вікно Ганна, щоб гучний тон не розтікався на сусідів
        x[i] = (x[i] - mean) * (0.5f - 0.5f * cosf(PI2 * i / SPEC_N));
    spec_fft(x, im);

    float bin_hz = (float)rate_hz / SPEC_N;
    int from = (int)(80 / bin_hz + 0.5f);  // нижче 80 Гц лише гул
    if (from < 1) from = 1;
    for (int b = 0; b < bands; b++) {  // межі ростуть у стільки ж разів, як чує вухо: 80 Гц .. 6 кГц
        int to = (int)(80 * powf(75, (b + 1.0f) / bands) / bin_hz + 0.5f);
        if (to <= from) to = from + 1;
        float e = 0;
        for (int i = from; i < to && i < SPEC_N / 2; i++) e += x[i] * x[i] + im[i] * im[i];
        out[b] = sqrtf(e) * 4 / SPEC_N;
        from = to;
    }
}

void agc_feed(agc_t *a, const float *in, int bands, float quiet, float *out)
{
    for (int b = 0; b < bands; b++) {
        float v = in[b];
        if (!a->frames) a->floor[b] = v;
        // Шум кімнати: донизу звикаємо швидко, догори дуже повільно, щоб не звикнути до музики
        a->floor[b] += (v - a->floor[b]) * (v < a->floor[b] ? 0.1f : 0.0003f);
        a->peak[b] = v > a->peak[b] ? v : a->peak[b] * 0.996f;  // за 60 кадрів/с спадає вдвічі за 3 с
        float lo = a->floor[b] * 2 + quiet, hi = a->peak[b];
        if (hi < lo * 2) hi = lo * 2;
        float l = (v - lo) / (hi - lo);
        out[b] = l < 0 ? 0 : l > 1 ? 1 : l;
    }
    if (!a->frames) a->frames = 1;
}
