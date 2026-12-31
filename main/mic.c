#include "mic.h"

#include "config.h"

#if USE_MIC
#include <math.h>
#include <stdatomic.h>
#include <string.h>

#include "app.h"
#include "detect.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "music.h"
#include "spectrum.h"

#define RATE  16000
#define HOP   256    // 16 мс
#define BLOCK 64     // 4 мс, крок пошуку оплесків
_Static_assert(LED_COUNT <= SPEC_BANDS, "смуг менше, ніж світлодіодів");

static const char *TAG = "mic";
static i2s_chan_handle_t s_rx;
static atomic_int s_level[LED_COUNT];  // 0..1000

static void mic_task(void *arg)
{
    static int32_t raw[HOP];
    static float ring[SPEC_N], work[SPEC_N];
    clap_t clap = {0};
    agc_t agc = {0};
    int silent = 0, skip = 30;  // перші пів секунди мікрофон прокидається
    bool warned = false;
    float dc = 0;
    while (1) {
        size_t got = 0;
        if (i2s_channel_read(s_rx, raw, sizeof(raw), &got, pdMS_TO_TICKS(1000)) != ESP_OK || got != sizeof(raw)) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        bool flat = true;  // справжній мікрофон завжди трохи шумить
        for (int i = 1; i < HOP; i++)
            if (raw[i] != raw[0]) { flat = false; break; }
        silent = flat ? silent + 1 : 0;
        if (silent == 125 && !warned) {  // 2 с
            warned = true;
            ESP_LOGW(TAG, "Мікрофон мовчить. Перевірте VDD=3V3, L/R=GND, WS=GPIO%d, SCK=GPIO%d, SD=GPIO%d",
                     PIN_MIC_WS, PIN_MIC_SCK, PIN_MIC_SD);
        }
        if (flat || skip > 0) {
            if (skip > 0) skip--;
            for (int i = 0; i < LED_COUNT; i++) atomic_store(&s_level[i], 0);
            continue;
        }

        memmove(ring, ring + HOP, (SPEC_N - HOP) * sizeof(float));
        float *in = ring + SPEC_N - HOP;
        for (int i = 0; i < HOP; i++) {
            float v = raw[i] / 2147483648.0f;
            dc += (v - dc) * 0.005f;  // у INMP441 є постійний зсув
            in[i] = v - dc;
        }

        // Власне п'єзо й клацання кнопок за оплески не рахуємо
        if (music_quiet_ms() < 500 || app_buttons_quiet_ms() < 500) clap_reset(&clap);
        else for (int b = 0; b < HOP; b += BLOCK) {
            float peak = 0;
            for (int i = b; i < b + BLOCK; i++) if (fabsf(in[i]) > peak) peak = fabsf(in[i]);
            if (clap_feed(&clap, peak, BLOCK * 1000 / RATE, CLAP_MIN_PCT / 100.0f, CLAP_RATIO)) {
                ESP_LOGI(TAG, "Подвійний оплеск");
                app_post(EV_GESTURE);
            }
        }

        float band[LED_COUNT], level[LED_COUNT];
        memcpy(work, ring, sizeof(work));
        spec_bands(work, RATE, LED_COUNT, band);
        agc_feed(&agc, band, LED_COUNT, MIC_QUIET / 100000.0f, level);
        for (int i = 0; i < LED_COUNT; i++) atomic_store(&s_level[i], (int)(level[i] * 1000));
    }
}

static esp_err_t setup(void)
{
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan, NULL, &s_rx), TAG, "channel");
    i2s_std_config_t cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = PIN_MIC_SCK,
            .ws = PIN_MIC_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = PIN_MIC_SD,
        },
    };
    cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;  // L/R мікрофона на GND = лівий канал
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_rx, &cfg), TAG, "std");
    // Без мікрофона пін висів би в повітрі й ловив завади, а так читає рівні нулі
    gpio_set_pull_mode(PIN_MIC_SD, GPIO_PULLDOWN_ONLY);
    ESP_RETURN_ON_ERROR(i2s_channel_enable(s_rx), TAG, "enable");
    return xTaskCreate(mic_task, "mic", 4096, NULL, 4, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

void mic_init(void)
{
    esp_err_t err = setup();
    if (err != ESP_OK) ESP_LOGW(TAG, "Мікрофон не працює: %s", esp_err_to_name(err));
}

float mic_level(int led) { return atomic_load(&s_level[led]) / 1000.0f; }
#else
void mic_init(void) {}
float mic_level(int led) { return 0; }
#endif
