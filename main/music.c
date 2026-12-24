// П'єзо грає ШІМ-сигналом 50 %: частота таймера LEDC це і є висота ноти.
#include "music.h"

#include <stdatomic.h>

#include "config.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "rtttl.h"
#include "songs.h"

#define TIMER   LEDC_TIMER_1    // таймер 0 зайнятий світлодіодами
#define CHANNEL LEDC_CHANNEL_5  // канали 0..4 теж
#define RES     LEDC_TIMER_10_BIT

typedef struct { int song; int freq; int ms; } cmd_t;  // song >= 0: пісня; -1: сигнал або стоп

static QueueHandle_t s_queue;  // довжина 1: важлива лише остання команда
static atomic_bool s_playing;
static atomic_int s_notes;

static void tone(int freq_hz)
{
    if (freq_hz > 0) ledc_set_freq(LEDC_LOW_SPEED_MODE, TIMER, freq_hz);
    // Половина періоду «вгору» дає найгучніший звук, менша частка тихіший
    int duty = freq_hz > 0 ? 512 * PIEZO_VOLUME / 100 * PIEZO_VOLUME / 100 : 0;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, CHANNEL, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, CHANNEL);
}

// Замість vTaskDelay чекаємо на черзі: нова команда перериває ноту одразу.
static bool wait_or_cmd(int ms)
{
    cmd_t dummy;
    return xQueuePeek(s_queue, &dummy, pdMS_TO_TICKS(ms)) == pdTRUE;
}

static void music_task(void *arg)
{
    cmd_t cmd;
    while (1) {
        xQueueReceive(s_queue, &cmd, portMAX_DELAY);
        if (cmd.song >= 0) {
            rtttl_t r;
            int freq, ms;
            atomic_store(&s_playing, true);
            if (rtttl_open(&r, SONGS[cmd.song].rtttl)) {
                while (rtttl_next(&r, &freq, &ms)) {
                    tone(freq);
                    if (freq) atomic_fetch_add(&s_notes, 1);
                    if (wait_or_cmd(ms * 9 / 10)) break;
                    tone(0);  // маленька пауза, щоб однакові ноти не злипалися
                    if (wait_or_cmd(ms / 10)) break;
                }
            }
            atomic_store(&s_playing, false);
        } else if (cmd.freq > 0) {
            tone(cmd.freq);
            wait_or_cmd(cmd.ms);
        }
        tone(0);
    }
}

void music_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = TIMER,
        .duty_resolution = RES,
        .freq_hz = 1000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ledc_channel_config_t ch = {
        .gpio_num = PIN_PIEZO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = CHANNEL,
        .timer_sel = TIMER,
        .duty = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch));
    s_queue = xQueueCreate(1, sizeof(cmd_t));
    xTaskCreate(music_task, "music", 3072, NULL, 6, NULL);
}

void music_play(int song)
{
    cmd_t c = {.song = song};
    xQueueOverwrite(s_queue, &c);
}

void music_stop(void)
{
    cmd_t c = {.song = -1};
    xQueueOverwrite(s_queue, &c);
}

void music_beep(int freq_hz, int ms)
{
    if (atomic_load(&s_playing)) return;
    cmd_t c = {.song = -1, .freq = freq_hz, .ms = ms};
    xQueueOverwrite(s_queue, &c);
}

bool music_playing(void) { return atomic_load(&s_playing); }
int music_note_count(void) { return atomic_load(&s_notes); }
const char *music_title(int song) { return SONGS[song].title; }
int music_song_count(void) { return SONG_COUNT; }
