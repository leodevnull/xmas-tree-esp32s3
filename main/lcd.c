#include "lcd.h"

#if USE_LCD
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "gfx.h"
#include "light.h"
#include "net.h"
#include "qrcode.h"
#include "store.h"
#include "text.h"

#define W 160
#define H 128
#define STRIP 1               // рядків за одну передачу. Зайвий такт псує все до її кінця, тому лише один
#define REFRESH_MS 1000       // повторюємо кадр, щоб випадково зіпсований рядок сам виправився
#define NEW_MS    15000       // нове привітання
#define OLD_MS    10000       // збережене
#define INVITE_MS 15000       // запрошення з QR-кодом

static const char *TAG = "lcd";
static esp_lcd_panel_handle_t s_panel;
static SemaphoreHandle_t s_sent;
static QueueHandle_t s_new;       // номери нових привітань
static uint8_t *s_px;             // W*H номерів кольорів
static uint16_t *s_strip;

enum { C_BG, C_TEXT, C_GOLD, C_GREEN, C_RED, C_WHITE, C_BLACK, C_COUNT };
// RGB565 зі старшим байтом першим, як чекає дисплей
#define RGB(r, g, b) __builtin_bswap16(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3)
static const uint16_t PALETTE[C_COUNT] = {
    [C_BG] = RGB(4, 28, 24), [C_TEXT] = RGB(255, 255, 255), [C_GOLD] = RGB(255, 205, 60),
    [C_GREEN] = RGB(60, 200, 110), [C_RED] = RGB(240, 60, 50), [C_WHITE] = RGB(255, 255, 255), [C_BLACK] = 0,
};

static bool on_sent(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *e, void *ctx)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_sent, &woken);
    return woken == pdTRUE;
}

static void rect(int x, int y, int w, int h, uint8_t c)
{
    for (int j = y < 0 ? 0 : y; j < y + h && j < H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < W; i++) s_px[j * W + i] = c;
}

static void text(int x, int y, const char *s, int scale, uint8_t c)
{
    for (; *s; x += 6 * scale) {
        const uint8_t *g = gfx_glyph(&s);
        for (int r = 0; r < 10; r++)
            for (int i = 0; i < 6; i++)
                if (g[r] & (0x20 >> i)) rect(x + i * scale, y + r * scale, scale, scale, c);
    }
}

static void text_center(int cx, int y, const char *s, int scale, uint8_t c)
{
    text(cx - text_len(s) * 3 * scale, y, s, scale, c);
}

static bool flush(void)
{
    for (int y = 0; y < H; y += STRIP) {
        for (int i = 0; i < W * STRIP; i++) s_strip[i] = PALETTE[s_px[y * W + i]];
        if (esp_lcd_panel_draw_bitmap(s_panel, 0, y, W, y + STRIP, s_strip) != ESP_OK) return false;
        if (xSemaphoreTake(s_sent, pdMS_TO_TICKS(200)) != pdTRUE) return false;  // буфер ще зайнятий
    }
    return true;
}

static void frame(uint8_t c)
{
    rect(0, 0, W, H, C_BG);
    rect(0, 0, W, 1, c);
    rect(0, H - 1, W, 1, c);
    rect(0, 0, 1, H, c);
    rect(W - 1, 0, 1, H, c);
}

static void draw_greeting(const greeting_t *g)
{
    char line[TEXT_LINE + 16];
    static char lines[8][TEXT_LINE];
    frame(C_GOLD);
    if (g->to[0]) snprintf(line, sizeof(line), "Для: %s", g->to);
    else strlcpy(line, "Для всіх", sizeof(line));
    text_center(W / 2, 4, line, 1, C_GOLD);
    snprintf(line, sizeof(line), "Від: %s", g->from);
    text_center(W / 2, H - 14, line, 1, C_GREEN);

    // Коротке привітання вдвічі більшими літерами, довге звичайними. Поле для тексту 18..110
    int scale = 2, step = 22, n = text_wrap(g->text, 13, lines, 4);
    bool split = false;  // великі літери не варті розірваних слів
    for (const char *p = g->text; *p;) {
        const char *e = strchr(p, ' ');
        char word[sizeof(g->text)];
        size_t len = e ? (size_t)(e - p) : strlen(p);
        memcpy(word, p, len);
        word[len] = 0;
        if (text_len(word) > 13) split = true;
        p += len;
        while (*p == ' ') p++;
    }
    if (n > 4 || split) {
        scale = 1;
        step = 11;
        n = text_wrap(g->text, 26, lines, 8);
        if (n > 8) n = 8;
    }
    int y = 18 + (92 - n * step) / 2;
    for (int i = 0; i < n; i++) text_center(W / 2, y + i * step, lines[i], scale, C_TEXT);
}

static bool s_qr_ok;
static void draw_qr(esp_qrcode_handle_t qr)
{
    int size = esp_qrcode_get_size(qr), box = 98;
    int scale = box / (size + 4);  // щонайменше 2 модулі білого поля з кожного боку
    if (scale < 2) return;
    int x0 = 4, y0 = 14, pad = (box - size * scale) / 2;
    rect(x0, y0, box, box, C_WHITE);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
            if (esp_qrcode_get_module(qr, x, y)) rect(x0 + pad + x * scale, y0 + pad + y * scale, scale, scale, C_BLACK);
    s_qr_ok = true;
}

static void draw_invite(const net_info_t *net)
{
    frame(C_GREEN);
    if (!net->connected && !net->ap) {
        text_center(W / 2, 40, "Привіт!", 2, C_GOLD);
        text_center(W / 2, 72, "Чекаю на Wi-Fi", 1, C_TEXT);
        return;
    }
    char url[40];
    snprintf(url, sizeof(url), "http://%s/privit", net->ip);
    s_qr_ok = false;
    esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
    cfg.display_func = draw_qr;
    cfg.max_qrcode_version = 6;
    cfg.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
    esp_qrcode_generate(&cfg, url);
    text_center(W / 2, 3, "Залиште привітання!", 1, C_GOLD);
    if (s_qr_ok) {
        static const char *const hint[] = {"Наведіть", "камеру", "телефона"};
        for (int i = 0; i < 3; i++) text_center(131, 22 + i * 12, hint[i], 1, C_TEXT);
        text_center(131, 66, "Wi-Fi:", 1, C_GREEN);
        // Назва може бути довгою, стовпчик уміщує 8 літер. Пароля тут не показуємо
        char name[33], part[3][TEXT_LINE];
        text_clean(name, sizeof(name), net->connected ? net->ssid : AP_SSID, 24);
        int n = text_wrap(name, 8, part, 3);
        for (int i = 0; i < n && i < 3; i++) text_center(131, 78 + i * 11, part[i], 1, C_TEXT);
    } else {
        text_center(W / 2, 50, "Відкрийте в телефоні", 1, C_TEXT);
    }
    text_center(W / 2, H - 13, url + 7, 1, C_TEXT);  // без http://
}

static void backlight(int pct)
{
    // 1024, а не 1023: на повній яскравості вихід має бути сталим, бо кожен імпульс може збити передачу
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_6, 1024 * pct / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_6);
}

static void lcd_task(void *arg)
{
    int old = 0, shown = 0;  // shown: номер привітання на екрані, 0 = запрошення
    TickType_t until = 0;
    char ip[16] = "-";
    int dim = -1;
    TickType_t sent = 0;  // коли востаннє передали кадр
    bool invite = true, first = true;
    while (1) {
        int id = 0;
        TickType_t now = xTaskGetTickCount();
        bool time_up = first || (int32_t)(now - until) >= 0;
        bool draw = false;
        greeting_t g;
        net_info_t net;
        net_get(&net);

        // Нове привітання показуємо одразу, а якщо на екрані вже нове, чекаємо його черги
        static bool showing_new;
        if ((time_up || !showing_new) && xQueueReceive(s_new, &id, 0) == pdTRUE) {
            if (store_greeting_by_id(id, &g)) {  // його могли вже видалити
                shown = id;
                showing_new = true;
                until = now + pdMS_TO_TICKS(NEW_MS);
                draw = true;
            }
        }
        if (!draw && shown && !store_greeting_by_id(shown, &g)) time_up = invite = true;  // видалили просто з екрана
        if (!draw && time_up) {
            showing_new = false;
            int count = store_greeting_count();
            if (!invite && count > 0 && store_greeting(old % count, &g)) {
                old = (old + 1) % count;
                shown = g.id;
                until = now + pdMS_TO_TICKS(OLD_MS);
            } else {
                shown = 0;
                until = now + pdMS_TO_TICKS(INVITE_MS);
            }
            invite = shown != 0;  // запрошення й привітання чергуються
            draw = true;
        }
        if (!shown && strcmp(ip, net.ip)) draw = true;  // адреса змінилася
        if (draw) {
            if (shown) draw_greeting(&g);
            else {
                strlcpy(ip, net.ip, sizeof(ip));
                draw_invite(&net);
            }
            if (!first) esp_lcd_panel_init(s_panel);  // поворот і формат кольору теж могли збитися
        }
        if (draw || xTaskGetTickCount() - sent >= pdMS_TO_TICKS(REFRESH_MS)) {
            if (!flush()) ESP_LOGW(TAG, "Кадр не передано");
            sent = xTaskGetTickCount();
            if (first) esp_lcd_panel_disp_on_off(s_panel, true);
            first = false;
        }
        if (dim != light_dim()) backlight(dim = light_dim());
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

static esp_err_t setup(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_2,  // 0 і 1 зайняті гірляндою та п'єзо
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = 200,  // що рідші фронти, то менше завад на SCK
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "timer");
    ledc_channel_config_t ch = {
        .gpio_num = PIN_LCD_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_6,
        .timer_sel = LEDC_TIMER_2,
        .duty = 0,  // засвітимо, коли буде що показати
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&ch), TAG, "backlight");

    s_sent = xSemaphoreCreateBinary();
    s_new = xQueueCreate(MAX_GREETINGS, sizeof(int));
    s_px = calloc(W, H);
    s_strip = heap_caps_malloc(W * STRIP * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s_sent || !s_new || !s_px || !s_strip) return ESP_ERR_NO_MEM;

    spi_bus_config_t bus = {
        .sclk_io_num = PIN_LCD_SCK,
        .mosi_io_num = PIN_LCD_SDA,
        .miso_io_num = GPIO_NUM_NC,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = W * STRIP * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "spi");
    // Фронти ШІМ підсвітки наводять на SCK зайвий такт, і команда або рядок зсувається на біт.
    // Слабкі виходи й режим 3 (нижче) роблять такі збої рідкісними, перевірено читанням пам'яті дисплея
    ESP_RETURN_ON_ERROR(gpio_set_drive_capability(PIN_LCD_SCK, GPIO_DRIVE_CAP_0), TAG, "sck");
    ESP_RETURN_ON_ERROR(gpio_set_drive_capability(PIN_LCD_SDA, GPIO_DRIVE_CAP_0), TAG, "sda");
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num = PIN_LCD_CS,
        .dc_gpio_num = PIN_LCD_DC,
        .spi_mode = 3,  // у спокої SCK = 1; дисплей так само читає дані на висхідному фронті
        .pclk_hz = LCD_MHZ * 1000 * 1000,
        .trans_queue_depth = 4,
        .on_color_trans_done = on_sent,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_cfg, &io), TAG, "io");
    // Окремого драйвера ST7735 в ESP-IDF немає, але основні команди в нього ті самі, що в ST7789
    esp_lcd_panel_dev_config_t cfg = {
        .reset_gpio_num = PIN_LCD_RST,
        .rgb_ele_order = LCD_BGR ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(io, &cfg, &s_panel), TAG, "panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel), TAG, "reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel), TAG, "init");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(s_panel, LCD_INVERT), TAG, "invert");
    // Кладемо екран на бік: 160x128
    ESP_RETURN_ON_ERROR(esp_lcd_panel_swap_xy(s_panel, true), TAG, "swap");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_mirror(s_panel, LCD_FLIP, !LCD_FLIP), TAG, "mirror");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_set_gap(s_panel, LCD_GAP_Y, LCD_GAP_X), TAG, "gap");
    // Окрема задача, щоб анімація OLED не чекала на цей дисплей
    return xTaskCreate(lcd_task, "lcd", 6144, NULL, 1, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

void lcd_init(void)
{
    esp_err_t err = setup();
    if (err != ESP_OK) ESP_LOGW(TAG, "Кольоровий дисплей не працює: %s", esp_err_to_name(err));
}

void lcd_greeting(int id) { if (s_new) xQueueSend(s_new, &id, 0); }
#else
void lcd_init(void) {}
#endif
