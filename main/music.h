#pragma once
#include <stdbool.h>

void music_init(void);
void music_play(int song);        // почати пісню, попередня обривається
void music_stop(void);
bool music_playing(void);
int  music_note_count(void);      // росте на 1 з кожною нотою, гірлянда за ним танцює
void music_beep(int freq_hz, int ms);  // короткий сигнал, якщо пісня не грає
const char *music_title(int song);
int  music_song_count(void);
