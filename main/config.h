// Усі налаштування проєкту в одному місці.
#pragma once

// ---------- Wi-Fi (лише 2,4 ГГц) потрібен тільки для точного часу ----------
// Без secrets.h або з порожньою назвою плата працюватиме без мережі: годинник піде від
// часу збірки прошивки, а біля відліку стоятиме знак «~».
// Дані мережі пишіть у secrets.h (зразок у secrets.example.h), він не потрапляє в git.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID     ""
#define WIFI_PASSWORD ""
#endif

#define TIMEZONE   "EET-2EEST,M3.5.0/3,M10.5.0/4"  // Київ
#define NTP_SERVER "pool.ntp.org"

// ---------- Піни ----------
#define PIN_LEDS       {4, 5, 6, 7, 15}  // GPIO -> резистор -> довга ніжка LED, коротка на GND
#define PIN_PIEZO      16                // GPIO -> резистор 220 Ом -> п'єзо -> GND
#define PIN_SDA        8
#define PIN_SCL        9
#define PIN_BTN_SCREEN 10                // кнопки: GPIO -> кнопка -> GND
#define PIN_BTN_MUSIC  11
#define PIN_BTN_LEDS   12

// ---------- Смаки ----------
#define PIEZO_VOLUME   100   // 1..100
#define LED_BRIGHTNESS 100   // 1..100
#define OLED_FLIP      0     // 1, якщо картинка догори дриґом
