#include "light.h"

#include "config.h"

#if USE_LDR
#include <stdatomic.h>

#include "app.h"
#include "detect.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define STEP_MS 20

static const char *TAG = "light";
static adc_oneshot_unit_handle_t s_adc;
static adc_channel_t s_ch;
static atomic_int s_dim = 100;

static int read_raw(void)
{
    int sum = 0, n = 0, v;
    for (int i = 0; i < 16; i++)
        if (adc_oneshot_read(s_adc, s_ch, &v) == ESP_OK) { sum += v; n++; }
    return n ? sum / n : 0;
}

// Вільний пін повторює внутрішній резистор: то майже 4095, то майже 0.
// Зовнішні 10 кОм і фоторезистор так сильно зрушити не дадуть.
static bool connected(void)
{
    gpio_set_pull_mode(PIN_LDR, GPIO_PULLUP_ONLY);
    vTaskDelay(pdMS_TO_TICKS(20));
    int up = read_raw();
    gpio_set_pull_mode(PIN_LDR, GPIO_PULLDOWN_ONLY);
    vTaskDelay(pdMS_TO_TICKS(20));
    int down = read_raw();
    gpio_set_pull_mode(PIN_LDR, GPIO_FLOATING);
    vTaskDelay(pdMS_TO_TICKS(20));
    return up - down < 3000;
}

static void light_task(void *arg)
{
    wave_t wave = {0};
    float avg = read_raw(), dim = 100;
    bool dark = false;
    TickType_t wake = xTaskGetTickCount();
    for (int t = 0;; t++) {
        int raw = read_raw();
        if (wave_feed(&wave, raw, STEP_MS, WAVE_MIN_LIGHT, WAVE_DROP_PCT)) {
            ESP_LOGI(TAG, "Помах рукою, світло %d", raw);
            app_post(EV_GESTURE);
        }
        // Середнє за кілька секунд, щоб помах чи блимання гірлянди не вмикали «ніч»
        avg += (raw - avg) * STEP_MS / 3000;
        if (dark ? avg > LDR_BRIGHT : avg < LDR_DARK) {
            dark = !dark;
            ESP_LOGI(TAG, "%s, світло %d", dark ? "Стемніло" : "Посвітлішало", (int)avg);
        }
        float target = dark ? LDR_NIGHT_PCT : 100;
        dim += (target - dim) * STEP_MS / 1000;
        atomic_store(&s_dim, (int)(dim + 0.5f));
        if (t % (30 * 1000 / STEP_MS) == 0) ESP_LOGI(TAG, "Світло %d із 4095", raw);
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(STEP_MS));
    }
}

static esp_err_t setup(void)
{
    adc_unit_t unit;
    ESP_RETURN_ON_ERROR(adc_oneshot_io_to_channel(PIN_LDR, &unit, &s_ch), TAG, "pin");
    adc_oneshot_unit_init_cfg_t cfg = {.unit_id = unit};
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&cfg, &s_adc), TAG, "adc");
    adc_oneshot_chan_cfg_t ch = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    ESP_RETURN_ON_ERROR(adc_oneshot_config_channel(s_adc, s_ch, &ch), TAG, "channel");
    if (!connected()) return ESP_ERR_NOT_FOUND;
    return xTaskCreate(light_task, "light", 3072, NULL, 3, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

void light_init(void)
{
    esp_err_t err = setup();
    if (err == ESP_ERR_NOT_FOUND) ESP_LOGW(TAG, "Фоторезистора на GPIO%d немає, яскравість не змінюється", PIN_LDR);
    else if (err != ESP_OK) ESP_LOGW(TAG, "Фоторезистор не працює: %s", esp_err_to_name(err));
}

int light_dim(void) { return atomic_load(&s_dim); }
#else
void light_init(void) {}
int light_dim(void) { return 100; }
#endif
