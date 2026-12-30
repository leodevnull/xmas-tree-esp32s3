#pragma once
#include <stdbool.h>

void music_init(void);
void music_play(int song);        // почати пісню зі store, попередня обривається
void music_play_text(const char *rtttl);  // мелодія, якої немає у списку
void music_stop(void);
bool music_playing(void);
int  music_quiet_ms(void);        // скільки мілісекунд п'єзо мовчить
int  music_note_count(void);      // росте на 1 з кожною нотою, гірлянда за ним танцює
void music_beep(int freq_hz, int ms);  // короткий сигнал, якщо пісня не грає
