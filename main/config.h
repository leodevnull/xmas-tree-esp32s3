// Усі налаштування проєкту в одному місці.
#pragma once

// ---------- Wi-Fi (лише 2,4 ГГц): точний час і сторінка налаштувань ----------
// Без secrets.h плата створить власну мережу AP_SSID, і домашню можна вказати на сторінці.
// Доки мережі немає, годинник іде від часу збірки, а біля відліку стоїть знак «~».
// Мережа, збережена на сторінці, має перевагу над цією.
// Дані мережі пишіть у secrets.h (зразок у secrets.example.h), він не потрапляє в git.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID     ""
#define WIFI_PASSWORD ""
#endif

#define AP_SSID    "Yalynka"   // власна мережа плати, пароль показує екран «Налаштування»
#define NET_HOST   "yalynka"   // адреса в домашній мережі: http://yalynka.local
#define TIMEZONE   "EET-2EEST,M3.5.0/3,M10.5.0/4"  // Київ
#define NTP_SERVER "pool.ntp.org"

// ---------- Піни ----------
// Гірлянда: 0 = світлодіоди прямо на пінах ESP32, 1 = через мікросхему 74HC595
#define USE_74HC595    1
#if USE_74HC595
#define LED_COUNT      8                 // 1..8, виходи по порядку: QA, QB, QC ...
#define PIN_595_SER    4                 // ніжка 14, дані
#define PIN_595_SRCLK  5                 // ніжка 11, такт
#define PIN_595_RCLK   6                 // ніжка 12, защіпка
#else
#define LED_COUNT      5
#define PIN_LEDS       {4, 5, 6, 7, 15}  // GPIO -> резистор -> довга ніжка LED, коротка на GND
#endif
#define PIN_PIEZO      16                // GPIO -> резистор 220 Ом -> п'єзо -> GND
#define PIN_SDA        8
#define PIN_SCL        9
#define PIN_BTN_SCREEN 10                // кнопки: GPIO -> кнопка -> GND
#define PIN_BTN_MUSIC  11
#define PIN_BTN_LEDS   12

// ---------- Інтерактив: чого не під'єднано, вимкніть нулем ----------
#define USE_TOUCH_STAR 1     // зірка з фольги, реагує на дотик
#define PIN_STAR       13    // GPIO -> дріт -> фольга, більше нічого (лише GPIO 1..14)
#define STAR_THRESHOLD 15    // чутливість, %: менше число = чутливіша. Підказки є в журналі
#define STAR_HOLD_MS   150   // стільки дотик має тривати без перерви, коротші імпульси це завади

#define USE_LDR        1     // фоторезистор: 3V3 -> фоторезистор -> GPIO -> 10 кОм -> GND
#define PIN_LDR        1     // лише GPIO 1..10: АЦП2 не працює разом із Wi-Fi
#define LDR_DARK       500   // нижче = темно, вище LDR_BRIGHT = світло (0..4095, значення є в журналі)
#define LDR_BRIGHT     800
#define LDR_NIGHT_PCT  25    // яскравість у темряві, % від звичайної
#define WAVE_DROP_PCT  35    // помах: на скільки % має впасти світло
#define WAVE_MIN_LIGHT 300   // у темряві помахів не шукаємо

#define USE_MIC        1     // мікрофон INMP441: VDD -> 3V3, GND і L/R -> GND
#define PIN_MIC_WS     17
#define PIN_MIC_SCK    18
#define PIN_MIC_SD     14
#define CLAP_MIN_PCT   4     // оплеск: найменша гучність, % від найбільшої. Не чує = зменште
#define CLAP_RATIO     5     // у скільки разів оплеск гучніший за середній шум
#define MIC_QUIET      15    // тиша для гірлянди: більше число = слабкі звуки не світять

#define USE_LCD        1     // кольоровий дисплей ST7735 1,8" 128x160 для привітань, VCC -> 3V3
#define PIN_LCD_SCK    21
#define PIN_LCD_SDA    47
#define PIN_LCD_DC     40    // на платі дисплея може бути підписано A0
#define PIN_LCD_RST    39
#define PIN_LCD_CS     41
#define PIN_LCD_BL     42    // підсвітка, підписано LED або BL
#define LCD_FLIP       0     // 1, якщо картинка догори дриґом
#define LCD_BGR        0     // 1, якщо червоне й синє переплутані
#define LCD_INVERT     0     // 1, якщо кольори як на негативі
#define LCD_GAP_X      0     // якщо по краях смужка сміття, спробуйте X 2 і Y 1
#define LCD_GAP_Y      0
#define LCD_MHZ        8     // швидкість SPI. Смуги чи зсунуті рядки = зменште до 4. ST7735 витримує до 15

// ---------- Смаки (гучність і яскравість початкові, далі їх міняє веб-сторінка) ----------
#define PIEZO_VOLUME   100   // 1..100
#define LED_BRIGHTNESS 100   // 1..100
#define OLED_FLIP      0     // 1, якщо картинка догори дриґом
