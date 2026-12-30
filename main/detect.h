// Розпізнавання жестів. Чиста математика без заліза, тож її можна перевірити на комп'ютері.
#pragma once
#include <stdbool.h>

// Помах рукою над фоторезистором: світло різко впало й за секунду повернулося.
typedef struct {
    float slow;        // повільне середнє, за яким видно «звичайне» світло
    int   covered_ms;  // скільки вже затулено, 0 = не затулено
    int   rest_ms;     // пауза після помаху
    bool  started;
} wave_t;

// v: світло 0..4095, dt_ms: час від минулого виклику. true, коли помах завершено.
bool wave_feed(wave_t *w, float v, int dt_ms, int min_light, int drop_pct);
