// Налаштування, мелодії та передбачення: живуть у пам'яті, зберігаються у флеші (розділ store).
// Доки нічого не змінено через веб, діють значення з config.h, songs.h і fortunes.h.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define MAX_SONGS     20
#define MAX_FORTUNES  64
#define MAX_STEPS     16
#define MAX_GREETINGS 20
#define NAME_CHARS    20   // ім'я в привітанні
#define GREET_CHARS   120
#define TITLE_CHARS   19   // стільки літер уміщується на екрані
#define FORTUNE_CHARS 20

typedef struct {
    char title[TITLE_CHARS * 2 + 1];  // кирилиця займає 2 байти
    char rtttl[1000];
    bool holiday;                     // саме вона грає опівночі
} song_t;

typedef struct { char line[3][FORTUNE_CHARS * 2 + 1]; } fortune_t;

typedef struct {
    int  id;                       // росте з кожним новим
    char from[NAME_CHARS * 2 + 1];
    char to[NAME_CHARS * 2 + 1];   // порожньо = для всіх
    char text[GREET_CHARS * 2 + 1];
} greeting_t;

typedef struct {
    uint8_t  volume;               // 0..100
    uint8_t  brightness;           // 0..100
    uint16_t speed;                // швидкість гірлянди, 20..300 %
    uint8_t  effect;
    uint8_t  steps;                // довжина власного візерунка, 1..MAX_STEPS
    uint8_t  pattern[MAX_STEPS];   // біт i = світлодіод i
} settings_t;

void store_init(void);

void store_get(settings_t *out);
bool store_set(const settings_t *s);   // set-функції: false, якщо не записалося у флеш

int  store_song_count(void);
bool store_song(int i, song_t *out);   // false, якщо такої немає
int  store_holiday_song(void);
bool store_set_songs(const song_t *list, int n);

int  store_fortune_count(void);
bool store_fortune(int i, fortune_t *out);
bool store_set_fortunes(const fortune_t *list, int n);

// Привітання гостей, від найстарішого. Коли місця немає, найстаріше зникає.
int  store_greeting_count(void);
bool store_greeting(int i, greeting_t *out);
bool store_greeting_by_id(int id, greeting_t *out);
bool store_add_greeting(greeting_t *g);   // заповнює g->id; false, якщо не записалося у флеш
bool store_delete_greeting(int id);       // 0 = усі

// Wi-Fi: збережене через веб має перевагу над secrets.h
void store_wifi(char ssid[33], char password[65]);
bool store_set_wifi(const char *ssid, const char *password);
void store_ap_password(char out[9]);   // випадковий, створюється під час першого запуску

bool store_erase(void);                // забути все; діє після перезавантаження
