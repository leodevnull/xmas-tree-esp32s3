#include "detect.h"

#define WAVE_MAX_MS  1000   // довше це вже не помах, а вимкнене світло
#define WAVE_MIN_MS  40     // коротше це завада
#define WAVE_REST_MS 600
#define WAVE_TAU_MS  2000.0f

bool wave_feed(wave_t *w, float v, int dt_ms, int min_light, int drop_pct)
{
    if (!w->started) {
        w->slow = v;
        w->started = true;
    }
    if (w->rest_ms > 0) w->rest_ms -= dt_ms;
    float low = w->slow * (100 - drop_pct) / 100;
    float back = w->slow * (100 - drop_pct / 2.0f) / 100;  // гістерезис: вийти важче, ніж зайти

    if (w->covered_ms > 0) {
        w->covered_ms += dt_ms;
        if (w->covered_ms > WAVE_MAX_MS) {  // світло так і не повернулося: звикаємо до нового
            w->covered_ms = 0;
            w->slow = v;
            return false;
        }
        if (v < back) return false;
        bool wave = w->covered_ms >= WAVE_MIN_MS && w->rest_ms <= 0;
        w->covered_ms = 0;
        if (wave) w->rest_ms = WAVE_REST_MS;
        return wave;
    }
    if (w->slow >= min_light && v < low) {
        w->covered_ms = dt_ms;
        return false;
    }
    w->slow += (v - w->slow) * dt_ms / (WAVE_TAU_MS + dt_ms);
    return false;
}
