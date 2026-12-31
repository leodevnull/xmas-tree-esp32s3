// Новорічна ялинка на ESP32-S3: OLED SSD1306, 5 світлодіодів, п'єзо, 3 кнопки.
//
// Кнопки:
//   ЕКРАН   ялинка -> відлік -> передбачення -> налаштування (адреса сторінки)
//   МУЗИКА  наступна мелодія; якщо вже грає, стоп. Тримати 2 с: репетиція свята
//   ВОГНІ   наступний ефект гірлянди
//
// Задачі FreeRTOS: buttons (опитування кнопок), leds (гірлянда), music (мелодії)
// і головна, яка приймає події та малює екран. Ще є веб-сервер (web.c): сторінка
// налаштувань і налагодження. Піни й Wi-Fi у config.h.
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "clock.h"
#include "config.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_ssd1306.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "gfx.h"
#include "lcd.h"
#include "leds.h"
#include "light.h"
#include "mic.h"
#include "music.h"
#include "net.h"
#include "scenes.h"
#include "star.h"
#include "store.h"
#include "web.h"
#include "weblog.h"

#define FRAME_MS     40              // 25 кадрів за секунду
#define PARTY_FRAMES (60 * 1000 / FRAME_MS)
#define TOAST_FRAMES (1500 / FRAME_MS)

static const char *TAG = "yalynka";

// ==================== Дисплей ====================
static esp_lcd_panel_handle_t s_panel;  // NULL, якщо дисплей не знайдено
static esp_lcd_panel_io_handle_t s_io;

static void oled_init(void)
{
    i2c_master_bus_handle_t bus;
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,  // на модулі є свої резистори, ці підстраховують
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));

    int addr = 0;
    if (i2c_master_probe(bus, 0x3C, 100) == ESP_OK) addr = 0x3C;
    else if (i2c_master_probe(bus, 0x3D, 100) == ESP_OK) addr = 0x3D;
    if (!addr) {
        ESP_LOGE(TAG, "Дисплей не відповідає. Перевірте SDA=GPIO%d, SCL=GPIO%d, VCC=3V3, GND", PIN_SDA, PIN_SCL);
        return;  // решта проєкту працює й без екрана
    }
    ESP_LOGI(TAG, "Дисплей знайдено за адресою 0x%02X", addr);

    esp_lcd_panel_io_i2c_config_t io_cfg = {
        .dev_addr = addr,
        .scl_speed_hz = 400 * 1000,
        .control_phase_bytes = 1,
        .dc_bit_offset = 6,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(bus, &io_cfg, &s_io));
    esp_lcd_panel_ssd1306_config_t vendor = {.height = SCR_H};
    esp_lcd_panel_dev_config_t cfg = {
        .reset_gpio_num = GPIO_NUM_NC,
        .bits_per_pixel = 1,
        .vendor_config = &vendor,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(s_io, &cfg, &s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(s_panel, !OLED_FLIP, !OLED_FLIP));
    gfx_clear();
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_panel, 0, 0, SCR_W, SCR_H, gfx_buf));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));
}

static portMUX_TYPE s_shot_lock = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_shot[sizeof(gfx_buf)];  // готовий кадр для веб-сторінки

void app_frame(uint8_t out[SCR_W * SCR_H / 8])
{
    taskENTER_CRITICAL(&s_shot_lock);
    memcpy(out, s_shot, sizeof(s_shot));
    taskEXIT_CRITICAL(&s_shot_lock);
}

static void oled_show(void)
{
    taskENTER_CRITICAL(&s_shot_lock);
    memcpy(s_shot, gfx_buf, sizeof(s_shot));
    taskEXIT_CRITICAL(&s_shot_lock);
    if (!s_panel) return;
    static int contrast = 0x7F;  // з таким контрастом SSD1306 вмикається
    int want = 0x7F * light_dim() * light_dim() / 10000;
    if (want < 1) want = 1;
    if (want != contrast && esp_lcd_panel_io_tx_param(s_io, 0x81, (uint8_t[]){want}, 1) == ESP_OK) contrast = want;
    // Поганий контакт на макетці не повинен перезавантажувати плату: лише попереджаємо
    if (esp_lcd_panel_draw_bitmap(s_panel, 0, 0, SCR_W, SCR_H, gfx_buf) != ESP_OK)
        ESP_LOGW(TAG, "Кадр не передано, перевірте дроти дисплея");
}

// ==================== Кнопки ====================
static QueueHandle_t s_events;

void app_post(event_t e) { xQueueSend(s_events, &e, 0); }

static atomic_uint s_btn_tick;  // коли востаннє хоч одна кнопка була натиснута
int app_buttons_quiet_ms(void) { return (int)pdTICKS_TO_MS(xTaskGetTickCount() - atomic_load(&s_btn_tick)); }

static void buttons_task(void *arg)
{
    static const int pin[3] = {PIN_BTN_SCREEN, PIN_BTN_MUSIC, PIN_BTN_LEDS};
    static const char *const name[3] = {"ЕКРАН", "МУЗИКА", "ВОГНІ"};
    int stable[3] = {0}, held[3] = {0};
    bool down[3] = {false}, long_sent[3] = {false};

    while (1) {
        for (int i = 0; i < 3; i++) {
            bool raw = gpio_get_level(pin[i]) == 0;  // натиснута кнопка замикає пін на GND
            if (raw) atomic_store(&s_btn_tick, xTaskGetTickCount());
            // Антидребезг: новий стан має протриматися 3 опитування поспіль (30 мс)
            stable[i] = raw != down[i] ? stable[i] + 1 : 0;
            if (stable[i] >= 3) {
                stable[i] = 0;
                down[i] = raw;
                if (down[i]) {
                    held[i] = 0;
                    long_sent[i] = false;
                } else if (!long_sent[i]) {  // коротке натискання рахуємо, коли відпустили
                    ESP_LOGI(TAG, "Кнопка %s", name[i]);
                    app_post((event_t)i);
                }
            }
            if (down[i] && i == EV_MUSIC && !long_sent[i] && ++held[i] >= 200) {  // 200 × 10 мс = 2 с
                long_sent[i] = true;
                app_post(EV_REHEARSAL);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void buttons_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << PIN_BTN_SCREEN | 1ULL << PIN_BTN_MUSIC | 1ULL << PIN_BTN_LEDS,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));
    s_events = xQueueCreate(8, sizeof(event_t));
    xTaskCreate(buttons_task, "buttons", 3072, NULL, 5, NULL);
}

// ==================== Головний цикл ====================
void app_main(void)
{
    weblog_init();
    srand(esp_random());
    store_init();
    leds_init();
    music_init();
    oled_init();
    scenes_init();
    clock_init();

    ESP_LOGI(TAG, "Самоперевірка: світлодіодів %d і 3 ноти", LED_COUNT);
    leds_self_test();
    const int notes[] = {1047, 1319, 1568};  // до, мі, соль
    for (int i = 0; i < 3; i++) {
        music_beep(notes[i], 150);
        vTaskDelay(pdMS_TO_TICKS(180));
    }
    leds_start();
    buttons_init();
    star_init();
    light_init();
    mic_init();
    net_init();
    lcd_init();
    web_init();

    screen_t screen = SCREEN_TREE;
    const char *toast = NULL;
    int toast_until = 0, party_until = 0, party_year = 0, song = -1;
    long prev_left = 0;
    TickType_t wake = xTaskGetTickCount();

    for (int frame = 0;; frame++) {
        moment_t m;
        clock_get(&m);
        bool party = frame < party_until;

        // Північ: відлік щойно закінчився і почався новий, на цілий рік
        bool midnight = prev_left > 0 && prev_left <= 5 && m.left_s > 86400;
        if (midnight && !party) {
            party = true;
            party_until = frame + PARTY_FRAMES;
            party_year = m.next_year - 1;
            song = store_holiday_song();
            music_play(song);
            toast = NULL;
        }
        if (m.left_s != prev_left && !party) {
            if (m.left_s == 60) screen = SCREEN_COUNTDOWN;  // останню хвилину показуємо самі
            if (m.left_s <= 10) music_beep(1760, 80);
        }
        prev_left = m.left_s;

        event_t e;
        while (xQueueReceive(s_events, &e, 0) == pdTRUE) {
            if (party && (e == EV_GESTURE || e == EV_GREETING)) continue;  // оплески, тіні й гості свято не зупиняють
            if (party) {  // будь-яка кнопка завершує святкування
                party = false;
                party_until = 0;
                music_stop();
                continue;
            }
            switch (e) {
            case EV_SCREEN:
                screen = (screen + 1) % SCREEN_COUNT;
                if (screen == SCREEN_FORTUNE) scene_new_fortune();
                toast = NULL;
                break;
            case EV_MUSIC:
                if (music_playing()) {
                    music_stop();
                    toast = "Тиша";
                } else {
                    song = (song + 1) % store_song_count();
                    music_play(song);
                    static song_t playing;  // static, бо toast показує назву ще кілька кадрів
                    toast = store_song(song, &playing) ? playing.title : NULL;
                }
                toast_until = frame + TOAST_FRAMES;
                break;
            case EV_GESTURE:
            case EV_LEDS: {
                settings_t set;
                store_get(&set);
                set.effect = (set.effect + 1) % leds_effect_count();
                store_set(&set);
                toast = leds_effect_name(set.effect);
                toast_until = frame + TOAST_FRAMES;
                break;
            }
            case EV_GREETING:  // саме привітання показує кольоровий дисплей
                leds_sparkle();
                if (m.left_s > 60 && !music_playing()) music_play_text("hi:d=16,o=6,b=140:g,8c7,e7,4g7");
                break;
            case EV_STAR:
                leds_sparkle();
                if (m.left_s <= 60) break;  // останню хвилину відлік не перекриваємо
                if (!music_playing()) music_play_text("star:d=16,o=6,b=160:c,e,g,8c7,g,4c7");
                scene_new_fortune();
                screen = SCREEN_FORTUNE;
                toast = NULL;
                break;
            case EV_REHEARSAL:
                party = true;
                party_until = frame + PARTY_FRAMES;
                party_year = m.next_year;
                song = store_holiday_song();
                music_play(song);
                toast = NULL;
                break;
            }
        }
        leds_party(party);

        if (party) scene_fireworks(frame, party_year);
        else if (screen == SCREEN_TREE) scene_tree(frame, &m);
        else if (screen == SCREEN_COUNTDOWN) scene_countdown(frame, &m);
        else if (screen == SCREEN_FORTUNE) scene_fortune(frame);
        else {
            net_info_t net;
            net_get(&net);
            scene_net(&net);
        }
        if (toast && !party) {
            if (frame < toast_until) scene_toast(toast);
            else toast = NULL;
        }
        oled_show();
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(FRAME_MS));
    }
}
