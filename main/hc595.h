// Зсувний регістр 74HC595: 8 виходів за 3 піни, кожен вихід зі своєю яскравістю.
#pragma once
#include <stdint.h>

void hc595_init(int pin_ser, int pin_srclk, int pin_rclk);
void hc595_set(int out, uint8_t level);  // out 0..7 = QA..QH, level 0..255
