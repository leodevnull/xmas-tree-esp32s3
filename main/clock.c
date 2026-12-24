#include "clock.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "config.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

static const char *TAG = "clock";
static atomic_bool s_exact;
static esp_timer_handle_t s_retry;

// "Dec 24 2026" + "21:30:00" -> системний час
static void set_build_time(void)
{
    static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    char mon[4] = {0};
    struct tm t = {.tm_isdst = -1};
    sscanf(__DATE__, "%3s %d %d", mon, &t.tm_mday, &t.tm_year);
    sscanf(__TIME__, "%d:%d:%d", &t.tm_hour, &t.tm_min, &t.tm_sec);
    const char *m = strstr(months, mon);
    t.tm_mon = m ? (int)(m - months) / 3 : 0;
    t.tm_year -= 1900;
    struct timeval tv = {.tv_sec = mktime(&t)};
    settimeofday(&tv, NULL);
}

static void on_sync(struct timeval *tv)
{
    atomic_store(&s_exact, true);
    ESP_LOGI(TAG, "Точний час отримано");
}

static void retry_cb(void *arg) { esp_wifi_connect(); }

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *e = data;
        ESP_LOGW(TAG, "Немає Wi-Fi (причина %d), спробую за 10 с", e->reason);
        esp_timer_stop(s_retry);
        esp_timer_start_once(s_retry, 10 * 1000 * 1000);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "Wi-Fi підключено");
    }
}

static void wifi_start(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    const esp_timer_create_args_t targs = {.callback = retry_cb, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&targs, &s_retry));

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi, NULL));

    wifi_config_t cfg = {0};
    strlcpy((char *)cfg.sta.ssid, WIFI_SSID, sizeof(cfg.sta.ssid));
    strlcpy((char *)cfg.sta.password, WIFI_PASSWORD, sizeof(cfg.sta.password));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));

    // SNTP сам дочекається мережі й далі щогодини звірятиме годинник
    esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG(NTP_SERVER);
    sntp.sync_cb = on_sync;
    ESP_ERROR_CHECK(esp_netif_sntp_init(&sntp));
    ESP_ERROR_CHECK(esp_wifi_start());
}

void clock_init(void)
{
    setenv("TZ", TIMEZONE, 1);
    tzset();
    set_build_time();
    if (strlen(WIFI_SSID) > 0) wifi_start();
    else ESP_LOGW(TAG, "Wi-Fi не задано в config.h, годинник іде від часу збірки");
}

void clock_get(moment_t *out)
{
    time_t now = time(NULL);
    localtime_r(&now, &out->now);
    struct tm ny = {.tm_year = out->now.tm_year + 1, .tm_mday = 1, .tm_isdst = -1};
    out->left_s = (long)(mktime(&ny) - now);
    out->next_year = out->now.tm_year + 1901;
    out->exact = atomic_load(&s_exact);
}
