#include "leds.h"

#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>

#include "config.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "music.h"

#define N 5
static const int s_pin[N] = PIN_LEDS;

enum { FX_WAVE, FX_CHASE, FX_TWINKLE, FX_BREATHE, FX_OFF, FX_COUNT };
static const char *const NAME[FX_COUNT] = {"Хвиля", "Біжучий вогник", "Мерехтіння", "Дихання", "Вимкнено"};
static atomic_int s_effect;
static atomic_bool s_party;

// level 0..1. Око бачить яскравість нелінійно, тому підносимо до степеня 2,2.
static void set_led(int i, float level)
{
    if (level < 0) level = 0;
    if (level > 1) level = 1;
    int duty = (int)(powf(level, 2.2f) * 1023 * LED_BRIGHTNESS / 100);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i);
}

static void leds_task(void *arg)
{
    float glow[N] = {0};  // поточна яскравість для ефектів зі згасанням
    int last_note = 0;
    TickType_t wake = xTaskGetTickCount();
    for (int t = 0;; t++) {  // крок 20 мс, тобто 50 кадрів за секунду
        int fx = atomic_load(&s_effect);
        for (int i = 0; i < N; i++) glow[i] *= 0.90f;

        if (atomic_load(&s_party)) {
            if (t % 3 == 0) glow[rand() % N] = 1;
            for (int i = 0; i < N; i++) set_led(i, glow[i]);
        } else if (fx == FX_OFF) {
            for (int i = 0; i < N; i++) set_led(i, 0);
        } else if (music_playing()) {  // кожна нова нота запалює наступний вогник
            int note = music_note_count();
            if (note != last_note) glow[note % N] = 1;
            last_note = note;
            for (int i = 0; i < N; i++) set_led(i, glow[i]);
        } else if (fx == FX_WAVE) {
            for (int i = 0; i < N; i++) set_led(i, 0.5f + 0.5f * sinf(t * 0.08f - i * 1.0f));
        } else if (fx == FX_CHASE) {  // туди й назад: 0 1 2 3 4 3 2 1
            int k = t / 7 % (2 * N - 2);
            glow[k < N ? k : 2 * N - 2 - k] = 1;
            for (int i = 0; i < N; i++) set_led(i, glow[i]);
        } else if (fx == FX_TWINKLE) {
            if (t % 9 == 0) glow[rand() % N] = 1;
            for (int i = 0; i < N; i++) set_led(i, 0.25f + 0.75f * glow[i]);
        } else {  // FX_BREATHE
            for (int i = 0; i < N; i++) set_led(i, 0.55f - 0.45f * cosf(t * 0.04f));
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}

void leds_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    for (int i = 0; i < N; i++) {
        ledc_channel_config_t ch = {
            .gpio_num = s_pin[i],
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = (ledc_channel_t)i,
            .timer_sel = LEDC_TIMER_0,
            .duty = 0,
        };
        ESP_ERROR_CHECK(ledc_channel_config(&ch));
    }
}

void leds_self_test(void)
{
    for (int i = 0; i < N; i++) {
        ESP_LOGI("test", "Світлодіод %d (GPIO%d)", i + 1, s_pin[i]);
        set_led(i, 1);
        vTaskDelay(pdMS_TO_TICKS(300));
        set_led(i, 0);
    }
}

void leds_start(void) { xTaskCreate(leds_task, "leds", 3072, NULL, 4, NULL); }
void leds_next_effect(void) { atomic_store(&s_effect, (atomic_load(&s_effect) + 1) % FX_COUNT); }
const char *leds_effect_name(void) { return NAME[atomic_load(&s_effect)]; }
void leds_party(bool on) { atomic_store(&s_party, on); }
