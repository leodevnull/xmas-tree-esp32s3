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
#include "hc595.h"
#include "light.h"
#include "mic.h"
#include "music.h"
#include "store.h"

#define N LED_COUNT
#if !USE_74HC595
static const int s_pin[N] = PIN_LEDS;
#endif

// Нові ефекти додаємо лише в кінець: у флеші збережено номер вибраного
enum {
    FX_WAVE, FX_CHASE, FX_TWINKLE, FX_BREATHE, FX_OFF, FX_CUSTOM,
#if USE_MIC
    FX_ROOM,
#endif
    FX_COUNT
};
static const char *const NAME[FX_COUNT] = {"Хвиля", "Біжучий вогник", "Мерехтіння", "Дихання", "Вимкнено", "Свій візерунок",
#if USE_MIC
    "Під музику кімнати",
#endif
};
static atomic_int s_identify = -1;   // світлодіод, який просять показати
static atomic_bool s_party;
static atomic_int s_sparkle;         // скільки кадрів мерехтіння лишилося

// level 0..1. Око бачить яскравість нелінійно, тому підносимо до степеня 2,2.
static void set_led(int i, float level, int brightness)
{
    if (level < 0) level = 0;
    if (level > 1) level = 1;
    float light = powf(level, 2.2f) * brightness / 100;
#if USE_74HC595
    hc595_set(i, (uint8_t)(light * 255 + 0.5f));
#else
    int duty = (int)(light * 1023);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i);
#endif
}

static void leds_task(void *arg)
{
    float glow[N] = {0};  // поточна яскравість для ефектів зі згасанням
    float level[N];
    float phase = 0;      // для плавних ефектів, у радіанах
    uint32_t ticks = 0;   // сума швидкостей; за 100 % росте на 100 щокадру
    int last_note = 0, show = -1, show_left = 0;
    TickType_t wake = xTaskGetTickCount();
    for (int t = 0;; t++) {  // крок 20 мс, тобто 50 кадрів за секунду
        settings_t set;
        store_get(&set);
        uint32_t before = ticks / 100;
        ticks += set.speed;
        uint32_t step = ticks / 100;  // «кадр» з урахуванням швидкості
        phase = fmodf(phase + 0.04f * set.speed / 100, 2 * (float)M_PI);
        for (int i = 0; i < N; i++) level[i] = glow[i] *= 0.90f;

        int ask = atomic_exchange(&s_identify, -1);
        if (ask >= 0) { show = ask; show_left = 75; }

        if (show_left > 0) {  // перевірка з веб-сторінки: 1,5 с горить лише один
            show_left--;
            for (int i = 0; i < N; i++) set_led(i, i == show, 100);
            vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
            continue;
        }

        // Свято завжди на повну, решта ефектів у темряві тьмяніють, але не гаснуть зовсім
        int bright = set.brightness;
        if (!atomic_load(&s_party) && bright > 0) {
            bright = bright * light_dim() / 100;
            if (bright < 1) bright = 1;
        }
        bool sparkle = atomic_load(&s_sparkle) > 0;
        if (sparkle) atomic_fetch_sub(&s_sparkle, 1);

        if (atomic_load(&s_party) || sparkle) {
            if (t % 3 == 0) glow[rand() % N] = 1;
            for (int i = 0; i < N; i++) level[i] = glow[i];
        } else if (set.effect == FX_OFF) {
            for (int i = 0; i < N; i++) level[i] = 0;
        } else if (music_playing()) {  // кожна нова нота запалює наступний вогник
            int note = music_note_count();
            if (note != last_note) glow[note % N] = 1;
            last_note = note;
            for (int i = 0; i < N; i++) level[i] = glow[i];
        } else if (set.effect == FX_WAVE) {
            for (int i = 0; i < N; i++) level[i] = 0.5f + 0.5f * sinf(phase * 2 - i * 1.0f);
        } else if (set.effect == FX_CHASE) {  // туди й назад: 0 1 2 3 4 3 2 1
            int k = N > 1 ? step / 7 % (2 * N - 2) : 0;
            glow[k < N ? k : 2 * N - 2 - k] = 1;
            for (int i = 0; i < N; i++) level[i] = glow[i];
        } else if (set.effect == FX_TWINKLE) {
            if (step / 9 != before / 9) glow[rand() % N] = 1;
            for (int i = 0; i < N; i++) level[i] = 0.25f + 0.75f * glow[i];
        } else if (set.effect == FX_CUSTOM) {  // за 100 % крок триває 0,3 с
            uint8_t mask = set.pattern[step / 15 % set.steps];
            for (int i = 0; i < N; i++) {
                if (mask >> i & 1) glow[i] = 1;
                level[i] = glow[i];
            }
#if USE_MIC
        } else if (set.effect == FX_ROOM) {  // кожен світлодіод слухає свої частоти: перший баси, останній високі
            for (int i = 0; i < N; i++) {
                float l = mic_level(i);
                if (l > glow[i]) glow[i] = l;
                level[i] = glow[i];
            }
#endif
        } else {  // FX_BREATHE
            for (int i = 0; i < N; i++) level[i] = 0.55f - 0.45f * cosf(phase);
        }
        for (int i = 0; i < N; i++) set_led(i, level[i], bright);
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}

void leds_init(void)
{
#if USE_74HC595
    hc595_init(PIN_595_SER, PIN_595_SRCLK, PIN_595_RCLK);
#else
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
#endif
}

void leds_self_test(void)
{
    for (int i = 0; i < N; i++) {
#if USE_74HC595
        ESP_LOGI("test", "Світлодіод %d (74HC595, вихід Q%c)", i + 1, 'A' + i);
#else
        ESP_LOGI("test", "Світлодіод %d (GPIO%d)", i + 1, s_pin[i]);
#endif
        set_led(i, 1, 100);
        vTaskDelay(pdMS_TO_TICKS(300));
        set_led(i, 0, 100);
    }
}

void leds_start(void) { xTaskCreate(leds_task, "leds", 3072, NULL, 4, NULL); }
int leds_effect_count(void) { return FX_COUNT; }
int leds_effect_custom(void) { return FX_CUSTOM; }
const char *leds_effect_name(int effect) { return NAME[effect]; }
void leds_identify(int led) { if (led >= 0 && led < N) atomic_store(&s_identify, led); }
void leds_sparkle(void) { atomic_store(&s_sparkle, 50); }
void leds_party(bool on) { atomic_store(&s_party, on); }
