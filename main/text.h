// Робота з текстом UTF-8 для екранів. Чиста логіка без заліза.
#pragma once
#include <stddef.h>

#define TEXT_LINE 64   // байтів на один рядок екрана, з нулем

// Лишає тільки те, що є в шрифті: типографські знаки спрощує, емодзі стають «*»,
// зайві пробіли зникають. Не більше max_chars літер, літеру навпіл не ріже.
// Повертає кількість літер.
int text_clean(char *out, size_t size, const char *in, int max_chars);
// Розбиває на рядки по width літер, не розриваючи слів (довші за рядок ріже).
// Повертає, скільки рядків потрібно; записує не більше max_lines.
int text_wrap(const char *s, int width, char lines[][TEXT_LINE], int max_lines);
int text_len(const char *s);   // у літерах
