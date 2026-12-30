// ESP32-S3 сам міряє ємність піна: коли до фольги торкається людина, вона зростає.
// Базовий рівень запам'ятовується під час запуску, далі мікросхема підлаштовує його сама.
#include "star.h"

#include "config.h"

#if USE_TOUCH_STAR
#include "app.h"
#include "driver/touch_sens.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define COOLDOWN_MS 1000

static const char *TAG = "star";
static touch_sensor_handle_t s_sens;
static touch_channel_handle_t s_chan;
static TaskHandle_t s_task;

static bool on_active(touch_sensor_handle_t sens, const touch_active_event_data_t *e, void *ctx)
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(s_task, &woken);
    return woken == pdTRUE;
}

// На скільки десятих відсотка ємність зараз більша за базову
static int excess(void)
{
    uint32_t now = 0, base = 0;
    if (touch_channel_read_data(s_chan, TOUCH_CHAN_DATA_TYPE_SMOOTH, &now) != ESP_OK ||
        touch_channel_read_data(s_chan, TOUCH_CHAN_DATA_TYPE_BENCHMARK, &base) != ESP_OK || !base) return 0;
    return (int)(((int64_t)now - base) * 1000 / base);
}

static void star_task(void *arg)
{
    TickType_t last_hint = 0;
    while (1) {
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100))) {
            int x = excess();
            ESP_LOGI(TAG, "Дотик до зірки: +%d.%d %%", x / 10, x % 10);
            app_post(EV_STAR);
            vTaskDelay(pdMS_TO_TICKS(COOLDOWN_MS));
            ulTaskNotifyTake(pdTRUE, 0);  // дотики під час паузи не рахуємо
            continue;
        }
        // Підказка для налаштування: дотик помітний, але до порога не дотягує
        int x = excess();
        if (x >= 10 && x < STAR_THRESHOLD * 10 && xTaskGetTickCount() - last_hint > pdMS_TO_TICKS(5000)) {
            last_hint = xTaskGetTickCount();
            ESP_LOGI(TAG, "Слабкий дотик: +%d.%d %%, поріг %d %% (STAR_THRESHOLD)", x / 10, x % 10, STAR_THRESHOLD);
        }
    }
}

static esp_err_t setup(void)
{
    touch_sensor_sample_config_t sample[] = {
        TOUCH_SENSOR_V2_DEFAULT_SAMPLE_CONFIG(500, TOUCH_VOLT_LIM_L_0V5, TOUCH_VOLT_LIM_H_2V2)};
    touch_sensor_config_t cfg = TOUCH_SENSOR_DEFAULT_BASIC_CONFIG(1, sample);
    ESP_RETURN_ON_ERROR(touch_sensor_new_controller(&cfg, &s_sens), TAG, "controller");
    touch_channel_config_t ch = {
        .active_thresh = {2000},  // тимчасовий, справжній рахуємо нижче від базового рівня
        .charge_speed = TOUCH_CHARGE_SPEED_7,
        .init_charge_volt = TOUCH_INIT_CHARGE_VOLT_DEFAULT,
    };
    // У ESP32-S3 номер каналу дотику збігається з номером GPIO (1..14)
    ESP_RETURN_ON_ERROR(touch_sensor_new_channel(s_sens, PIN_STAR, &ch, &s_chan), TAG, "channel");
    touch_sensor_filter_config_t filter = TOUCH_SENSOR_DEFAULT_FILTER_CONFIG();
    ESP_RETURN_ON_ERROR(touch_sensor_config_filter(s_sens, &filter), TAG, "filter");

    ESP_RETURN_ON_ERROR(touch_sensor_enable(s_sens), TAG, "enable");
    for (int i = 0; i < 5; i++)
        ESP_RETURN_ON_ERROR(touch_sensor_trigger_oneshot_scanning(s_sens, 2000), TAG, "scan");
    ESP_RETURN_ON_ERROR(touch_sensor_disable(s_sens), TAG, "disable");
    uint32_t base = 0;
    ESP_RETURN_ON_ERROR(touch_channel_read_data(s_chan, TOUCH_CHAN_DATA_TYPE_BENCHMARK, &base), TAG, "read");
    ch.active_thresh[0] = base * STAR_THRESHOLD / 100;
    ESP_RETURN_ON_ERROR(touch_sensor_reconfig_channel(s_chan, &ch), TAG, "threshold");
    ESP_LOGI(TAG, "Зірка на GPIO%d: базовий рівень %lu, поріг +%d %%", PIN_STAR, (unsigned long)base, STAR_THRESHOLD);

    if (xTaskCreate(star_task, "star", 3072, NULL, 4, &s_task) != pdPASS) return ESP_ERR_NO_MEM;
    touch_event_callbacks_t cb = {.on_active = on_active};
    ESP_RETURN_ON_ERROR(touch_sensor_register_callbacks(s_sens, &cb, NULL), TAG, "callbacks");
    ESP_RETURN_ON_ERROR(touch_sensor_enable(s_sens), TAG, "enable");
    return touch_sensor_start_continuous_scanning(s_sens);
}

void star_init(void)
{
    esp_err_t err = setup();
    if (err != ESP_OK) ESP_LOGW(TAG, "Зірка не працює: %s", esp_err_to_name(err));
}
#else
void star_init(void) {}
#endif
