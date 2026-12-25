#include "net.h"

#include <stdio.h>
#include <string.h>

#include "clock.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "mdns.h"
#include "nvs_flash.h"
#include "store.h"

#define RETRY_US      (10 * 1000 * 1000)
#define FAILS_FOR_AP  3   // після стількох невдач поспіль вмикаємо власну мережу

static const char *TAG = "net";
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static net_info_t s_info;
static wifi_config_t s_ap_cfg;
static esp_timer_handle_t s_retry;
static int s_fails;

static void set_state(bool connected, bool ap, const char *ip)
{
    taskENTER_CRITICAL(&s_lock);
    s_info.connected = connected;
    s_info.ap = ap;
    strlcpy(s_info.ip, ip, sizeof(s_info.ip));
    taskEXIT_CRITICAL(&s_lock);
}

void net_get(net_info_t *out)
{
    taskENTER_CRITICAL(&s_lock);
    *out = s_info;
    taskEXIT_CRITICAL(&s_lock);
}

int net_rssi(void)
{
    wifi_ap_record_t ap;
    return s_info.connected && esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.rssi : 0;
}

static void retry_cb(void *arg)
{
    // Пошук домашньої мережі перемикає канал і рве зв'язок тому, хто зараз
    // на сторінці через точку доступу. Тому чекаємо, доки він від'єднається.
    wifi_sta_list_t clients;
    if (s_info.ap && esp_wifi_ap_get_sta_list(&clients) == ESP_OK && clients.num > 0) {
        esp_timer_start_once(s_retry, RETRY_US);
        return;
    }
    esp_wifi_connect();
}

static void ap_start(bool with_sta)
{
    esp_err_t err = esp_wifi_set_mode(with_sta ? WIFI_MODE_APSTA : WIFI_MODE_AP);
    if (err == ESP_OK) err = esp_wifi_set_config(WIFI_IF_AP, &s_ap_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Точка доступу не запустилася: %s", esp_err_to_name(err));
        return;
    }
    set_state(false, true, "192.168.4.1");
    ESP_LOGI(TAG, "Власна мережа «%s», сторінка http://192.168.4.1", AP_SSID);
    // printf, а не ESP_LOG: пароль видно лише в послідовному порту, не у веб-журналі
    printf("Пароль мережі %s: %s\n", AP_SSID, s_info.ap_password);
}

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *e = data;
        ESP_LOGW(TAG, "Немає Wi-Fi (причина %d), спробую за 10 с", e->reason);
        if (s_info.connected) set_state(false, false, "");
        if (++s_fails >= FAILS_FOR_AP && !s_info.ap) ap_start(true);
        esp_timer_stop(s_retry);
        esp_timer_start_once(s_retry, RETRY_US);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        char ip[16];
        snprintf(ip, sizeof(ip), IPSTR, IP2STR(&e->ip_info.ip));
        if (s_info.ap) esp_wifi_set_mode(WIFI_MODE_STA);
        s_fails = 0;
        set_state(true, false, ip);
        ESP_LOGI(TAG, "Wi-Fi підключено, сторінка http://%s.local або http://%s", NET_HOST, ip);
    }
}

static void mdns_start(void)
{
    if (mdns_init() != ESP_OK) {
        ESP_LOGW(TAG, "mDNS не запустився, заходьте за IP-адресою");
        return;
    }
    mdns_hostname_set(NET_HOST);
    mdns_instance_name_set("Ялинка");
    mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);
}

void net_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    char password[65];
    store_wifi(s_info.ssid, password);
    store_ap_password(s_info.ap_password);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t *sta = esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();
    esp_netif_set_hostname(sta, NET_HOST);

    const esp_timer_create_args_t targs = {.callback = retry_cb, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&targs, &s_retry));

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    strlcpy((char *)s_ap_cfg.ap.ssid, AP_SSID, sizeof(s_ap_cfg.ap.ssid));
    strlcpy((char *)s_ap_cfg.ap.password, s_info.ap_password, sizeof(s_ap_cfg.ap.password));
    s_ap_cfg.ap.channel = 1;
    s_ap_cfg.ap.max_connection = 4;
    s_ap_cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;

    if (s_info.ssid[0]) {
        wifi_config_t cfg = {0};
        // Назва на 32 байти й ключ на 64 символи займають поле повністю, без нуля в кінці
        memcpy(cfg.sta.ssid, s_info.ssid, strnlen(s_info.ssid, sizeof(cfg.sta.ssid)));
        memcpy(cfg.sta.password, password, strnlen(password, sizeof(cfg.sta.password)));
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
        clock_sync_start();
    } else {
        ap_start(false);
    }
    mdns_start();
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_ps(WIFI_PS_NONE);  // живлення від USB, зате сторінка відповідає без затримок
}
