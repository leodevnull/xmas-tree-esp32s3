// Розбір мелодій у форматі RTTTL (той самий, що в старих телефонах Nokia).
#pragma once
#include <stdbool.h>

typedef struct {
    const char *p;       // місце в рядку
    int dur, oct, bpm;   // значення за замовчуванням із заголовка
} rtttl_t;

bool rtttl_open(rtttl_t *r, const char *song);
// Наступна нота. freq_hz = 0 означає паузу. false, коли мелодія закінчилася.
bool rtttl_next(rtttl_t *r, int *freq_hz, int *ms);
// Перевірка всієї мелодії: NULL, якщо все гаразд, інакше місце помилки в рядку.
const char *rtttl_check(const char *song);
