// Останні 8 КБ журналу ESP_LOG у пам'яті, щоб читати їх через веб без кабелю.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define WEBLOG_SIZE 8192

void weblog_init(void);
// Копіює те, що з'явилося після позиції *from, і пересуває її. Повертає кількість байтів.
size_t weblog_read(uint32_t *from, char out[WEBLOG_SIZE]);
