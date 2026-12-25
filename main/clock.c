#include "clock.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "config.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"

static const char *TAG = "clock";
static atomic_bool s_exact;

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

// SNTP сам дочекається мережі й далі щогодини звірятиме годинник
void clock_sync_start(void)
{
    esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG(NTP_SERVER);
    sntp.sync_cb = on_sync;
    ESP_ERROR_CHECK(esp_netif_sntp_init(&sntp));
}

void clock_init(void)
{
    setenv("TZ", TIMEZONE, 1);
    tzset();
    set_build_time();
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
