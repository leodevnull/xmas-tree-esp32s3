#include "store.h"

#include <string.h>

#include "bootloader_random.h"
#include "config.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_random.h"
#include "fortunes.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "songs.h"

#define PART "store"

static const char *TAG = "store";
static SemaphoreHandle_t s_lock;  // тримаємо лише на час копіювання, ніколи під час запису у флеш
static nvs_handle_t s_nvs;
static bool s_ready;              // флеш доступний

static settings_t s_set;
static song_t s_song[MAX_SONGS];
static fortune_t s_fortune[MAX_FORTUNES];
static greeting_t s_greeting[MAX_GREETINGS];
static int s_songs, s_fortunes, s_greetings;

static void lock(void) { xSemaphoreTake(s_lock, portMAX_DELAY); }
static void unlock(void) { xSemaphoreGive(s_lock); }

static bool save(const char *key, const void *data, size_t size)
{
    if (!s_ready) return false;
    esp_err_t err = nvs_set_blob(s_nvs, key, data, size);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    if (err != ESP_OK) ESP_LOGE(TAG, "Не вдалося зберегти %s: %s", key, esp_err_to_name(err));
    return err == ESP_OK;
}

// Повертає кількість елементів або 0, якщо запису немає чи він від іншої версії прошивки
static int load(const char *key, void *data, size_t item, int max)
{
    size_t size = 0;
    if (!s_ready || nvs_get_blob(s_nvs, key, NULL, &size) != ESP_OK) return 0;
    if (size == 0 || size % item || size > item * max) return 0;
    return nvs_get_blob(s_nvs, key, data, &size) == ESP_OK ? (int)(size / item) : 0;
}

static esp_err_t open_partition(void)
{
    esp_err_t err = nvs_flash_init_partition(PART);
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_RETURN_ON_ERROR(nvs_flash_erase_partition(PART), TAG, "erase");
        err = nvs_flash_init_partition(PART);
    }
    ESP_RETURN_ON_ERROR(err, TAG, "init");
    return nvs_open_from_partition(PART, "yalynka", NVS_READWRITE, &s_nvs);
}

void store_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    s_ready = open_partition() == ESP_OK;
    if (!s_ready) ESP_LOGE(TAG, "Розділ store недоступний, зміни не збережуться. Прошийте плату через idf.py flash");

    if (load("settings", &s_set, sizeof(s_set), 1) != 1)
        s_set = (settings_t){
            .volume = PIEZO_VOLUME, .brightness = LED_BRIGHTNESS, .speed = 100,
            .steps = 6, .pattern = {0x15, 0x0A, 0x15, 0x0A, 0x1F, 0x00},
        };

    s_songs = load("songs", s_song, sizeof(song_t), MAX_SONGS);
    if (!s_songs) {
        memset(s_song, 0, sizeof(s_song));
        for (; s_songs < DEFAULT_SONG_COUNT && s_songs < MAX_SONGS; s_songs++) {
            strlcpy(s_song[s_songs].title, DEFAULT_SONGS[s_songs].title, sizeof(s_song->title));
            strlcpy(s_song[s_songs].rtttl, DEFAULT_SONGS[s_songs].rtttl, sizeof(s_song->rtttl));
            s_song[s_songs].holiday = s_songs == DEFAULT_HOLIDAY_SONG;
        }
    }

    s_fortunes = load("fortunes", s_fortune, sizeof(fortune_t), MAX_FORTUNES);
    if (!s_fortunes) {
        memset(s_fortune, 0, sizeof(s_fortune));
        for (; s_fortunes < DEFAULT_FORTUNE_COUNT && s_fortunes < MAX_FORTUNES; s_fortunes++)
            for (int l = 0; l < 3; l++)
                strlcpy(s_fortune[s_fortunes].line[l], DEFAULT_FORTUNES[s_fortunes][l], sizeof(s_fortune->line[l]));
    }

    s_greetings = load("greetings", s_greeting, sizeof(greeting_t), MAX_GREETINGS);
}

void store_get(settings_t *out)
{
    lock();
    *out = s_set;
    unlock();
}

bool store_set(const settings_t *s)
{
    lock();
    s_set = *s;
    unlock();
    return save("settings", s, sizeof(*s));
}

int store_song_count(void)
{
    lock();
    int n = s_songs;
    unlock();
    return n;
}

bool store_song(int i, song_t *out)
{
    lock();
    bool ok = i >= 0 && i < s_songs;
    if (ok) *out = s_song[i];
    unlock();
    return ok;
}

int store_holiday_song(void)
{
    int found = 0;
    lock();
    for (int i = 0; i < s_songs; i++)
        if (s_song[i].holiday) found = i;
    unlock();
    return found;
}

bool store_set_songs(const song_t *list, int n)
{
    lock();
    memcpy(s_song, list, n * sizeof(song_t));
    s_songs = n;
    unlock();
    return save("songs", list, n * sizeof(song_t));
}

int store_fortune_count(void)
{
    lock();
    int n = s_fortunes;
    unlock();
    return n;
}

bool store_fortune(int i, fortune_t *out)
{
    lock();
    bool ok = i >= 0 && i < s_fortunes;
    if (ok) *out = s_fortune[i];
    unlock();
    return ok;
}

bool store_set_fortunes(const fortune_t *list, int n)
{
    lock();
    memcpy(s_fortune, list, n * sizeof(fortune_t));
    s_fortunes = n;
    unlock();
    return save("fortunes", list, n * sizeof(fortune_t));
}

int store_greeting_count(void)
{
    lock();
    int n = s_greetings;
    unlock();
    return n;
}

bool store_greeting(int i, greeting_t *out)
{
    lock();
    bool ok = i >= 0 && i < s_greetings;
    if (ok) *out = s_greeting[i];
    unlock();
    return ok;
}

bool store_greeting_by_id(int id, greeting_t *out)
{
    bool ok = false;
    lock();
    for (int i = 0; i < s_greetings && !ok; i++)
        if (s_greeting[i].id == id) {
            *out = s_greeting[i];
            ok = true;
        }
    unlock();
    return ok;
}

// Змінює список лише задача веб-сервера, тому писати у флеш можна вже без замка
static bool save_greetings(void)
{
    if (s_greetings) return save("greetings", s_greeting, s_greetings * sizeof(greeting_t));
    if (!s_ready) return false;
    esp_err_t err = nvs_erase_key(s_nvs, "greetings");
    if (err == ESP_ERR_NVS_NOT_FOUND) return true;
    return err == ESP_OK && nvs_commit(s_nvs) == ESP_OK;
}

bool store_add_greeting(greeting_t *g)
{
    lock();
    g->id = s_greetings ? s_greeting[s_greetings - 1].id + 1 : 1;
    if (s_greetings == MAX_GREETINGS) {
        memmove(s_greeting, s_greeting + 1, (MAX_GREETINGS - 1) * sizeof(greeting_t));
        s_greetings--;
    }
    s_greeting[s_greetings++] = *g;
    unlock();
    return save_greetings();
}

bool store_delete_greeting(int id)
{
    lock();
    int n = 0;
    for (int i = 0; i < s_greetings; i++)
        if (id && s_greeting[i].id != id) s_greeting[n++] = s_greeting[i];
    s_greetings = n;
    unlock();
    return save_greetings();
}

// Назва й пароль одним записом, щоб не лишилася половина від старої мережі
typedef struct { char ssid[33]; char password[65]; } wifi_t;

void store_wifi(char ssid[33], char password[65])
{
    wifi_t w = {0};
    if (load("wifi", &w, sizeof(w), 1) != 1) {
        strlcpy(w.ssid, WIFI_SSID, sizeof(w.ssid));
        strlcpy(w.password, WIFI_PASSWORD, sizeof(w.password));
    }
    memcpy(ssid, w.ssid, sizeof(w.ssid));
    memcpy(password, w.password, sizeof(w.password));
}

bool store_set_wifi(const char *ssid, const char *password)
{
    wifi_t w = {0};
    strlcpy(w.ssid, ssid, sizeof(w.ssid));
    strlcpy(w.password, password, sizeof(w.password));
    return save("wifi", &w, sizeof(w));
}

void store_ap_password(char out[9])
{
    if (load("ap_pass", out, 9, 1) == 1) return;
    static const char abc[] = "abcdefghjkmnpqrstuvwxyz23456789";  // без схожих i/l/1 та o/0
    bootloader_random_enable();  // Wi-Fi ще вимкнено, справжній шум треба ввімкнути окремо
    for (int i = 0; i < 8; i++) out[i] = abc[esp_random() % (sizeof(abc) - 1)];
    bootloader_random_disable();
    out[8] = 0;
    save("ap_pass", out, 9);
}

bool store_erase(void)
{
    // Пароль власної точки доступу лишаємо: він потрібен, щоб повернутися на сторінку
    char ap[9];
    store_ap_password(ap);
    if (!s_ready || nvs_erase_all(s_nvs) != ESP_OK) return false;
    return save("ap_pass", ap, sizeof(ap));
}
