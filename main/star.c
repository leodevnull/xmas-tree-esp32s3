// ESP32-S3 сам міряє ємність піна: коли до фольги торкається людина, вона зростає.
// Базовий рівень ведемо самі: апаратний після дотику хвилинами не повертається до норми.
#include "star.h"

#include "config.h"

#if USE_TOUCH_STAR
#include "app.h"
#include "driver/touch_sens.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define STEP_MS        20
#define BUTTON_REST_MS 500
#define RELEASE_MS     400   // контакт із фольгою мерехтить, коротший розрив це ще той самий дотик
#define STUCK_MS       5000
#define BASE_UP_MS     3000  // базовий рівень росте повільно, щоб не з'їсти дотик,
#define BASE_DOWN_MS   300   // а падає швидко: без пальця ємність менша

static const char *TAG = "star";
static touch_sensor_handle_t s_sens;
static touch_channel_handle_t s_chan;

static float s_base;

// На скільки десятих відсотка ємність зараз більша за базову
static int excess(void)
{
    uint32_t now = 0;
    if (touch_channel_read_data(s_chan, TOUCH_CHAN_DATA_TYPE_SMOOTH, &now) != ESP_OK || !now) return 0;
    if (s_base <= 0) s_base = now;
    int x = (int)((now - s_base) * 1000 / s_base);
    if (x < STAR_THRESHOLD * 10) s_base += (now - s_base) * STEP_MS / (now < s_base ? BASE_DOWN_MS : BASE_UP_MS);
    return x;
}

static void star_task(void *arg)
{
    TickType_t last_hint = 0;
    int held = 0, peak = 0;   // скільки мс триває дотик і його найбільша сила
    int away = 0;             // скільки мс зірки не торкаються
    bool done = false;        // цей дотик уже враховано або відкинуто, чекаємо, доки відпустять
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(STEP_MS));
        int x = excess();
        // Палець на кнопці чи її дроті зсуває ємність і тут, тож такий дотик відкидаємо до відпускання
        if (app_buttons_quiet_ms() < BUTTON_REST_MS) done = true;

        if (x >= STAR_THRESHOLD * 10) {
            held += STEP_MS;
            away = 0;
            if (x > peak) peak = x;
            if (!done && held >= STAR_HOLD_MS) {
                done = true;
                ESP_LOGI(TAG, "Дотик до зірки: +%d.%d %%", peak / 10, peak % 10);
                app_post(EV_STAR);
            }
            if (held >= STUCK_MS) {  // так довго не торкаються: змінився базовий рівень
                ESP_LOGW(TAG, "Зірка «натиснута» вже %d с, беру новий базовий рівень", STUCK_MS / 1000);
                s_base = 0;  // наступний замір стане базовим
                held = 0;
            }
            continue;
        }
        // Підказка для налаштування: дотик закороткий або до порога не дотягує
        if (!done && (held > 0 || x >= STAR_THRESHOLD * 5) && xTaskGetTickCount() - last_hint > pdMS_TO_TICKS(5000)) {
            last_hint = xTaskGetTickCount();
            if (held > 0) ESP_LOGI(TAG, "Закороткий дотик: +%d.%d %%, %d мс із %d (STAR_HOLD_MS)", peak / 10, peak % 10, held, STAR_HOLD_MS);
            else ESP_LOGI(TAG, "Слабкий дотик: +%d.%d %%, поріг %d %% (STAR_THRESHOLD)", x / 10, x % 10, STAR_THRESHOLD);
        }
        held = peak = 0;
        if (away < RELEASE_MS) away += STEP_MS;
        if (away >= RELEASE_MS) done = false;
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

    ESP_RETURN_ON_ERROR(touch_sensor_enable(s_sens), TAG, "enable");
    ESP_RETURN_ON_ERROR(touch_sensor_start_continuous_scanning(s_sens), TAG, "start");
    return xTaskCreate(star_task, "star", 3072, NULL, 4, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

void star_init(void)
{
    esp_err_t err = setup();
    if (err != ESP_OK) ESP_LOGW(TAG, "Зірка не працює: %s", esp_err_to_name(err));
}
#else
void star_init(void) {}
#endif
