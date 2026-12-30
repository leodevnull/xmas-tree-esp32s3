#pragma once
#include <stdbool.h>

void leds_init(void);
void leds_self_test(void);          // засвітити по черзі, поки задача ще не працює
void leds_start(void);
int  leds_effect_count(void);
const char *leds_effect_name(int effect);
void leds_identify(int led);        // на 1,5 с засвітити лише один, щоб перевірити дроти
void leds_sparkle(void);            // секунда мерехтіння, навіть якщо гірлянду вимкнено
void leds_party(bool on);           // новорічне мерехтіння поверх вибраного ефекту
