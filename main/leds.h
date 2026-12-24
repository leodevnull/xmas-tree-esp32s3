#pragma once
#include <stdbool.h>

void leds_init(void);
void leds_self_test(void);          // засвітити по черзі, поки задача ще не працює
void leds_start(void);
void leds_next_effect(void);
const char *leds_effect_name(void);
void leds_party(bool on);           // новорічне мерехтіння поверх вибраного ефекту
