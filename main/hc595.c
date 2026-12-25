// 74HC595 вміє лише «увімкнено» або «вимкнено», тож плавну яскравість робимо самі.
// Метод зветься BAM (bit angle modulation): яскравість 0..255 розкладаємо на 8 бітів
// і показуємо кожен біт пропорційно до його ваги: 40 мкс, 80, 160 ... 5120.
// Повний цикл триває 10,2 мс, тобто близько 98 разів за секунду, око бачить рівне світло.
// На весь цикл потрібно лише 8 переривань.
#include "hc595.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/gptimer.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"

#define LSB_US 40

static gpio_num_t s_ser, s_srclk, s_rclk;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_next[8];   // s_next[b]: стан 8 виходів у момент показу біта b
static uint8_t s_now[8];    // копія, яку показує переривання
static int s_bit;

static void shift_out(uint8_t v)
{
    for (int i = 7; i >= 0; i--) {     // першим іде QH, останнім QA
        gpio_set_level(s_ser, (v >> i) & 1);
        gpio_set_level(s_srclk, 1);    // фронт SRCLK зсуває регістр на один біт
        gpio_set_level(s_srclk, 0);
    }
    gpio_set_level(s_rclk, 1);         // фронт RCLK виводить усі 8 бітів на ніжки разом
    gpio_set_level(s_rclk, 0);
}

static bool on_alarm(gptimer_handle_t timer, const gptimer_alarm_event_data_t *e, void *ctx)
{
    if (s_bit == 0) {  // нові яскравості беремо лише на початку циклу, щоб не блимало
        portENTER_CRITICAL_ISR(&s_lock);
        memcpy(s_now, s_next, sizeof(s_now));
        portEXIT_CRITICAL_ISR(&s_lock);
    }
    shift_out(s_now[s_bit]);
    gptimer_alarm_config_t next = {.alarm_count = e->count_value + (LSB_US << s_bit)};
    gptimer_set_alarm_action(timer, &next);
    s_bit = (s_bit + 1) & 7;
    return false;
}

// Входи мікросхеми нічого не тягнуть, тож вільна лінія слухається слабкої підтяжки,
// а замкнена на живлення, землю чи сусідню лінію ні.
static void check_lines(const int pin[3])
{
    static const char *const name[3] = {"SER", "SRCLK", "RCLK"};
    bool ok = true;
    for (int i = 0; i < 3; i++) {
        gpio_set_direction(pin[i], GPIO_MODE_INPUT);
        gpio_set_pull_mode(pin[i], GPIO_PULLDOWN_ONLY);
    }
    for (int i = 0; i < 3; i++) {
        esp_rom_delay_us(200);
        int low = gpio_get_level(pin[i]);
        gpio_set_pull_mode(pin[i], GPIO_PULLUP_ONLY);
        esp_rom_delay_us(200);
        int high = gpio_get_level(pin[i]);
        gpio_set_pull_mode(pin[i], GPIO_PULLDOWN_ONLY);
        if (low || !high) {
            ESP_LOGE("595", "%s (GPIO%d) замкнено на %s", name[i], pin[i], low ? "3V3" : "GND");
            ok = false;
            continue;
        }
        gpio_set_direction(pin[i], GPIO_MODE_OUTPUT);
        gpio_set_level(pin[i], 1);
        esp_rom_delay_us(200);
        for (int j = 0; j < 3; j++)
            if (j != i && gpio_get_level(pin[j])) {
                ESP_LOGE("595", "%s і %s з'єднані між собою (або %s на 3V3)", name[i], name[j], name[j]);
                ok = false;
            }
        gpio_set_direction(pin[i], GPIO_MODE_INPUT);
    }
    for (int i = 0; i < 3; i++) gpio_set_pull_mode(pin[i], GPIO_FLOATING);
    if (ok) ESP_LOGI("595", "Лінії SER, SRCLK, RCLK без замикань");
}

void hc595_init(int pin_ser, int pin_srclk, int pin_rclk)
{
    s_ser = pin_ser;
    s_srclk = pin_srclk;
    s_rclk = pin_rclk;
    check_lines((const int[]){pin_ser, pin_srclk, pin_rclk});
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << pin_ser | 1ULL << pin_srclk | 1ULL << pin_rclk,
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&io));
    gpio_set_level(s_srclk, 0);
    gpio_set_level(s_rclk, 0);
    shift_out(0);  // після ввімкнення в регістрі випадкове сміття, гасимо його

    gptimer_handle_t timer;
    gptimer_config_t cfg = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = 1000 * 1000,  // 1 відлік = 1 мкс
    };
    ESP_ERROR_CHECK(gptimer_new_timer(&cfg, &timer));
    gptimer_event_callbacks_t cb = {.on_alarm = on_alarm};
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(timer, &cb, NULL));
    gptimer_alarm_config_t first = {.alarm_count = 1000};
    ESP_ERROR_CHECK(gptimer_set_alarm_action(timer, &first));
    ESP_ERROR_CHECK(gptimer_enable(timer));
    ESP_ERROR_CHECK(gptimer_start(timer));
}

void hc595_set(int out, uint8_t level)
{
    if (out < 0 || out > 7) return;
    portENTER_CRITICAL(&s_lock);
    for (int b = 0; b < 8; b++) {
        if (level >> b & 1) s_next[b] |= 1u << out;
        else s_next[b] &= ~(1u << out);
    }
    portEXIT_CRITICAL(&s_lock);
}
