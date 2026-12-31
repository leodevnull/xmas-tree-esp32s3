// Те, що головний цикл показує іншим модулям (зараз веб-сторінці).
#pragma once
#include <stdint.h>

#include "gfx.h"

typedef enum { EV_SCREEN, EV_MUSIC, EV_LEDS, EV_REHEARSAL, EV_STAR, EV_GESTURE, EV_GREETING } event_t;

int  app_buttons_quiet_ms(void);                  // скільки мс кнопок не торкалися
void app_post(event_t e);                          // те саме, що натиснути кнопку
void app_frame(uint8_t out[SCR_W * SCR_H / 8]);    // копія останнього кадру екрана
