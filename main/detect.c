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

#define CLAP_GAP_MIN 150
#define CLAP_GAP_MAX 600
#define CLAP_LEN_MAX 120    // довший звук це не оплеск
#define CLAP_TAU_MS  300.0f

void clap_reset(clap_t *c) { *c = (clap_t){0}; }

bool clap_feed(clap_t *c, float peak, int dt_ms, float min_peak, float ratio)
{
    if (!c->started) {
        c->avg = peak;
        c->started = true;
    }
    if (c->since_ms < 10000) c->since_ms += dt_ms;

    bool loud = c->loud_ms > 0;
    if (!loud && peak > min_peak && peak > c->avg * ratio) {  // початок різкого звуку
        if (c->count > 0 && c->since_ms < CLAP_GAP_MIN) c->bad = true;  // тріск, а не оплески
        c->count++;
        c->since_ms = 0;
        c->loud_ms = dt_ms;
    } else if (loud) {
        c->loud_ms += dt_ms;
        if (c->loud_ms > CLAP_LEN_MAX) c->bad = true;
        if (peak < min_peak || peak < c->avg * ratio / 2) c->loud_ms = 0;
    }
    // Самі оплески середнього майже не змінюють, а суцільний шум змінює швидко
    float v = peak < min_peak * 2 ? peak : min_peak * 2;
    c->avg += (v - c->avg) * dt_ms / (CLAP_TAU_MS + dt_ms);

    if (c->count > 0 && c->loud_ms == 0 && c->since_ms > CLAP_GAP_MAX) {  // серія закінчилася
        bool twice = c->count == 2 && !c->bad;
        c->count = 0;
        c->bad = false;
        return twice;
    }
    return false;
}
