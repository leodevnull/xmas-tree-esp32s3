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

// Подвійний оплеск: рівно два різкі коротких звуки з паузою 150..600 мс і тиша після них.
// Ритмічна музика й овації дають три й більше, тому не рахуються.
typedef struct {
    float avg;         // середня гучність
    int   since_ms;    // час від останнього оплеску
    int   count;       // скільки оплесків уже в серії
    int   loud_ms;     // скільки триває поточний гучний звук
    bool  started, bad;
} clap_t;

// peak: найбільша амплітуда за dt_ms (0..1). true, коли подвійний оплеск підтверджено.
bool clap_feed(clap_t *c, float peak, int dt_ms, float min_peak, float ratio);
void clap_reset(clap_t *c);   // забути почуте, коли грає п'єзо
