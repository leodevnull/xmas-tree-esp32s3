// Кольоровий дисплей ST7735 1,8" 128x160: привітання гостей і QR-код сторінки, де їх пишуть.
#pragma once

#include "config.h"

void lcd_init(void);
#if USE_LCD
void lcd_greeting(int id);   // показати нове привітання, кілька стають у чергу
#endif
