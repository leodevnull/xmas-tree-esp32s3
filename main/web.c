// GET  /            сторінка (web/index.html)
// GET  /api/state   налаштування, мелодії, передбачення
// GET  /api/status  стан плати
// GET  /api/log     журнал, ?from=N продовжує з місця X-Log-Next
// GET  /api/frame   кадр екрана: 1024 байти у форматі SSD1306
// GET  /privit      сторінка для гостей (web/privit.html)
// GET  /api/greetings  збережені привітання
// POST /api/greeting   нове привітання від гостя
// POST /api/greetings  видалити: {"delete": номер} або {"clear": true}
// POST /api/settings, /api/songs, /api/fortunes, /api/wifi, /api/action
//
// POST вимагає заголовка X-Yalynka: чужий сайт у браузері не може його додати,
// тож не керуватиме ялинкою за вашою спиною. Пароля на сторінці немає:
// нею може користуватися кожен у тій самій мережі.
#include "web.h"

#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "cJSON.h"
#include "clock.h"
#include "config.h"
#include "esp_app_desc.h"
#include "esp_check.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gfx.h"
#include "lcd.h"
#include "leds.h"
#include "music.h"
#include "net.h"
#include "rtttl.h"
#include "store.h"
#include "text.h"
#include "weblog.h"

#define MAX_BODY (40 * 1024)

static const char *TAG = "web";
extern const char index_start[] asm("_binary_index_html_start");
extern const char index_end[] asm("_binary_index_html_end");

// ==================== Допоміжне ====================
static esp_err_t fail(httpd_req_t *req, const char *status, const char *text)
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    return httpd_resp_sendstr(req, text);
}
#define BAD(req, text) fail(req, "400 Bad Request", text)

static esp_err_t saved(httpd_req_t *req, bool ok)
{
    if (!ok) return fail(req, "500 Internal Server Error", "Діє, але не записалося у флеш: зникне після вимкнення");
    return httpd_resp_sendstr(req, "ok");
}

static esp_err_t send_json(httpd_req_t *req, cJSON *json)
{
    char *text = json ? cJSON_PrintUnformatted(json) : NULL;
    cJSON_Delete(json);
    if (!text) return fail(req, "500 Internal Server Error", "Бракує пам'яті");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, text);
    free(text);
    return err;
}

// Тіло запиту як JSON. NULL: відповідь із помилкою вже надіслано.
static cJSON *read_json_max(httpd_req_t *req, size_t max)
{
    if (httpd_req_get_hdr_value_len(req, "X-Yalynka") == 0) {
        fail(req, "403 Forbidden", "Потрібен заголовок X-Yalynka");
        return NULL;
    }
    if (req->content_len == 0 || req->content_len > max) {
        BAD(req, "Порожній або завеликий запит");
        return NULL;
    }
    char *body = malloc(req->content_len + 1);
    if (!body) {
        fail(req, "500 Internal Server Error", "Бракує пам'яті");
        return NULL;
    }
    size_t got = 0;
    int timeouts = 0;
    while (got < req->content_len) {
        int n = httpd_req_recv(req, body + got, req->content_len - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 3) continue;
        if (n <= 0) {
            free(body);
            fail(req, "408 Request Timeout", "Запит обірвався");
            return NULL;
        }
        got += n;
    }
    body[got] = 0;
    cJSON *json = cJSON_Parse(body);
    free(body);
    if (!json) BAD(req, "Це не JSON");
    return json;
}

static cJSON *read_json(httpd_req_t *req) { return read_json_max(req, MAX_BODY); }

// Текст, що вміститься на екрані. Довжину рахуємо в літерах, а не в байтах.
static bool copy_text(const cJSON *item, char *out, size_t size, int max_chars)
{
    const char *s = cJSON_GetStringValue(item);
    if (!s || strlen(s) >= size || gfx_text_width(s) > max_chars * 6) return false;
    strlcpy(out, s, size);
    return true;
}

// Необов'язкове число: якщо поля немає, *out не змінюється
static bool read_int(const cJSON *json, const char *key, int min, int max, int *out)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(json, key);
    if (!v) return true;
    if (!cJSON_IsNumber(v) || v->valuedouble < min || v->valuedouble > max) return false;
    *out = v->valueint;
    return true;
}

static void restart_cb(void *arg) { esp_restart(); }

static void restart_soon(void)  // щоб відповідь устигла дійти до браузера
{
    static esp_timer_handle_t timer;
    const esp_timer_create_args_t args = {.callback = restart_cb, .name = "restart"};
    if (!timer) ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    esp_timer_start_once(timer, 1000 * 1000);
}

// ==================== GET ====================
static esp_err_t get_index(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    return httpd_resp_send(req, index_start, index_end - index_start);
}

static esp_err_t get_state(httpd_req_t *req)
{
    song_t *song = malloc(sizeof(song_t));  // 1 КБ, шкода стеку
    if (!song) return fail(req, "500 Internal Server Error", "Бракує пам'яті");
    cJSON *json = cJSON_CreateObject();

    settings_t set;
    store_get(&set);
    cJSON *s = cJSON_AddObjectToObject(json, "settings");
    cJSON_AddNumberToObject(s, "volume", set.volume);
    cJSON_AddNumberToObject(s, "brightness", set.brightness);
    cJSON_AddNumberToObject(s, "speed", set.speed);
    cJSON_AddNumberToObject(s, "effect", set.effect);
    cJSON *pattern = cJSON_AddArrayToObject(s, "pattern");
    for (int i = 0; i < set.steps; i++) cJSON_AddItemToArray(pattern, cJSON_CreateNumber(set.pattern[i]));

    cJSON *effects = cJSON_AddArrayToObject(json, "effects");
    for (int i = 0; i < leds_effect_count(); i++)
        cJSON_AddItemToArray(effects, cJSON_CreateString(leds_effect_name(i)));

    cJSON *songs = cJSON_AddArrayToObject(json, "songs");
    for (int i = 0; store_song(i, song); i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "title", song->title);
        cJSON_AddStringToObject(o, "rtttl", song->rtttl);
        cJSON_AddBoolToObject(o, "holiday", song->holiday);
        cJSON_AddItemToArray(songs, o);
    }
    free(song);

    cJSON *fortunes = cJSON_AddArrayToObject(json, "fortunes");
    fortune_t f;
    for (int i = 0; store_fortune(i, &f); i++) {
        cJSON *lines = cJSON_CreateArray();
        for (int l = 0; l < 3; l++) cJSON_AddItemToArray(lines, cJSON_CreateString(f.line[l]));
        cJSON_AddItemToArray(fortunes, lines);
    }

    cJSON *max = cJSON_AddObjectToObject(json, "max");
    cJSON_AddNumberToObject(max, "songs", MAX_SONGS);
    cJSON_AddNumberToObject(max, "fortunes", MAX_FORTUNES);
    cJSON_AddNumberToObject(max, "steps", MAX_STEPS);
    cJSON_AddNumberToObject(max, "leds", LED_COUNT);
    cJSON_AddNumberToObject(max, "greetings", USE_LCD ? MAX_GREETINGS : 0);
    cJSON_AddNumberToObject(json, "custom", leds_effect_custom());
    cJSON_AddNumberToObject(max, "rtttl", sizeof(((song_t *)0)->rtttl) - 1);

    net_info_t net;
    net_get(&net);
    cJSON_AddStringToObject(json, "ssid", net.ssid);
    return send_json(req, json);
}

static const char *reset_reason(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "увімкнення живлення";
    case ESP_RST_SW:       return "програмне перезавантаження";
    case ESP_RST_PANIC:    return "збій програми (panic)";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "зависання (watchdog)";
    case ESP_RST_BROWNOUT: return "просіла напруга живлення";
    case ESP_RST_USB:      return "скидання через USB";
    case ESP_RST_EXT:      return "кнопка RESET";
    default:               return "невідомо";
    }
}

static esp_err_t get_status(httpd_req_t *req)
{
    moment_t m;
    clock_get(&m);
    char now[24];
    strftime(now, sizeof(now), "%Y-%m-%d %H:%M:%S", &m.now);
    net_info_t net;
    net_get(&net);

    cJSON *json = cJSON_CreateObject();
    cJSON_AddNumberToObject(json, "uptime", esp_timer_get_time() / 1000000);
    cJSON_AddStringToObject(json, "time", now);
    cJSON_AddBoolToObject(json, "exact", m.exact);
    cJSON_AddNumberToObject(json, "heap", esp_get_free_heap_size());
    cJSON_AddNumberToObject(json, "heap_min", esp_get_minimum_free_heap_size());
    cJSON_AddBoolToObject(json, "connected", net.connected);
    cJSON_AddBoolToObject(json, "ap", net.ap);
    cJSON_AddStringToObject(json, "ssid", net.connected ? net.ssid : AP_SSID);
    cJSON_AddStringToObject(json, "ip", net.ip);
    cJSON_AddNumberToObject(json, "rssi", net_rssi());
    cJSON_AddStringToObject(json, "reset", reset_reason());
    const esp_app_desc_t *app = esp_app_get_description();
    cJSON_AddStringToObject(json, "version", app->version);
    cJSON_AddStringToObject(json, "idf", app->idf_ver);
    return send_json(req, json);
}

static esp_err_t get_log(httpd_req_t *req)
{
    static char text[WEBLOG_SIZE];  // запити обробляє одна задача, тож static безпечний
    char query[32], value[12], next[12];
    uint32_t from = 0;
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
        httpd_query_key_value(query, "from", value, sizeof(value)) == ESP_OK)
        from = strtoul(value, NULL, 10);
    size_t n = weblog_read(&from, text);
    snprintf(next, sizeof(next), "%lu", (unsigned long)from);
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "X-Log-Next", next);
    return httpd_resp_send(req, text, n);
}

static esp_err_t get_frame(httpd_req_t *req)
{
    uint8_t frame[SCR_W * SCR_H / 8];
    app_frame(frame);
    httpd_resp_set_type(req, "application/octet-stream");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, (const char *)frame, sizeof(frame));
}

// ==================== POST ====================
static esp_err_t post_settings(httpd_req_t *req)
{
    cJSON *json = read_json(req);
    if (!json) return ESP_OK;
    settings_t set;
    store_get(&set);
    int volume = set.volume, brightness = set.brightness, speed = set.speed, effect = set.effect;
    bool ok = read_int(json, "volume", 0, 100, &volume) && read_int(json, "brightness", 0, 100, &brightness) &&
              read_int(json, "speed", 20, 300, &speed) && read_int(json, "effect", 0, leds_effect_count() - 1, &effect);

    const cJSON *pattern = cJSON_GetObjectItemCaseSensitive(json, "pattern");
    if (pattern) {
        int n = cJSON_GetArraySize(pattern), i = 0;
        ok = ok && cJSON_IsArray(pattern) && n >= 1 && n <= MAX_STEPS;
        const cJSON *v;
        if (ok) {
            cJSON_ArrayForEach(v, pattern) {
                if (!cJSON_IsNumber(v) || v->valueint < 0 || v->valueint >= 1 << LED_COUNT) ok = false;
                set.pattern[i++] = (uint8_t)v->valueint;
            }
            set.steps = n;
        }
    }
    cJSON_Delete(json);
    if (!ok) return BAD(req, "Значення поза дозволеними межами");
    set.volume = volume;
    set.brightness = brightness;
    set.speed = speed;
    set.effect = effect;
    return saved(req, store_set(&set));
}

static esp_err_t post_songs(httpd_req_t *req)
{
    cJSON *json = read_json(req);
    if (!json) return ESP_OK;
    int n = cJSON_GetArraySize(json);
    if (!cJSON_IsArray(json) || n < 1 || n > MAX_SONGS) {
        cJSON_Delete(json);
        return BAD(req, "Має бути від 1 до 20 мелодій");
    }
    song_t *list = calloc(n, sizeof(song_t));
    if (!list) {
        cJSON_Delete(json);
        return fail(req, "500 Internal Server Error", "Бракує пам'яті");
    }
    char error[160] = "";
    int i = 0;
    const cJSON *o;
    cJSON_ArrayForEach(o, json) {
        song_t *s = &list[i++];
        const char *rtttl = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(o, "rtttl"));
        if (!copy_text(cJSON_GetObjectItemCaseSensitive(o, "title"), s->title, sizeof(s->title), TITLE_CHARS) || !s->title[0])
            snprintf(error, sizeof(error), "Мелодія %d: назва має бути від 1 до %d символів", i, TITLE_CHARS);
        else if (!rtttl || strlen(rtttl) >= sizeof(s->rtttl))
            snprintf(error, sizeof(error), "Мелодія %d: ноти довші за %d символів", i, (int)sizeof(s->rtttl) - 1);
        else if (rtttl_check(rtttl))
            snprintf(error, sizeof(error), "Мелодія %d: помилка в нотах біля «%.20s»", i, rtttl_check(rtttl));
        if (error[0]) break;
        strlcpy(s->rtttl, rtttl, sizeof(s->rtttl));
        s->holiday = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(o, "holiday"));
    }
    cJSON_Delete(json);
    esp_err_t err = error[0] ? BAD(req, error) : saved(req, store_set_songs(list, n));
    free(list);
    return err;
}

static esp_err_t post_fortunes(httpd_req_t *req)
{
    cJSON *json = read_json(req);
    if (!json) return ESP_OK;
    int n = cJSON_GetArraySize(json);
    if (!cJSON_IsArray(json) || n < 1 || n > MAX_FORTUNES) {
        cJSON_Delete(json);
        return BAD(req, "Має бути від 1 до 64 передбачень");
    }
    fortune_t *list = calloc(n, sizeof(fortune_t));
    if (!list) {
        cJSON_Delete(json);
        return fail(req, "500 Internal Server Error", "Бракує пам'яті");
    }
    int i = 0, bad = 0;
    const cJSON *o;
    cJSON_ArrayForEach(o, json) {
        fortune_t *f = &list[i++];
        bool ok = cJSON_IsArray(o) && cJSON_GetArraySize(o) == 3;
        for (int l = 0; ok && l < 3; l++)
            ok = copy_text(cJSON_GetArrayItem(o, l), f->line[l], sizeof(f->line[l]), FORTUNE_CHARS);
        if (!ok || !f->line[0][0]) { bad = i; break; }
    }
    cJSON_Delete(json);
    char error[128];
    snprintf(error, sizeof(error), "Передбачення %d: до 3 рядків по %d символів, перший не порожній", bad, FORTUNE_CHARS);
    esp_err_t err = bad ? BAD(req, error) : saved(req, store_set_fortunes(list, n));
    free(list);
    return err;
}

static esp_err_t post_wifi(httpd_req_t *req)
{
    cJSON *json = read_json(req);
    if (!json) return ESP_OK;
    const char *ssid = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "ssid"));
    const char *password = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "password"));
    size_t pl = password ? strlen(password) : 0;
    esp_err_t err;
    if (!ssid || !ssid[0] || strlen(ssid) > 32) err = BAD(req, "Назва мережі: від 1 до 32 байтів");
    else if (!password || (pl > 0 && pl < 8) || pl > 64) err = BAD(req, "Пароль: від 8 до 64 символів або порожньо для відкритої мережі");
    else if (!store_set_wifi(ssid, password)) err = fail(req, "500 Internal Server Error", "Не вдалося записати у флеш");
    else {
        ESP_LOGI(TAG, "Нову мережу збережено, перезавантажуюся");
        err = httpd_resp_sendstr(req, "ok");
        restart_soon();
    }
    cJSON_Delete(json);
    return err;
}

static esp_err_t post_action(httpd_req_t *req)
{
    cJSON *json = read_json(req);
    if (!json) return ESP_OK;
    const char *act = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "do"));
    const char *error = NULL;
    if (!act) error = "Немає поля do";
    else if (!strcmp(act, "screen")) app_post(EV_SCREEN);
    else if (!strcmp(act, "music")) app_post(EV_MUSIC);
    else if (!strcmp(act, "leds")) app_post(EV_LEDS);
    else if (!strcmp(act, "party")) app_post(EV_REHEARSAL);
    else if (!strcmp(act, "stop")) music_stop();
    else if (!strcmp(act, "play")) {
        const char *rtttl = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "rtttl"));
        if (!rtttl || strlen(rtttl) >= sizeof(((song_t *)0)->rtttl) || rtttl_check(rtttl)) error = "Помилка в нотах";
        else music_play_text(rtttl);
    } else if (!strcmp(act, "led")) {
        int led = -1;
        if (!read_int(json, "led", 0, LED_COUNT - 1, &led) || led < 0) error = "Немає світлодіода з таким номером";
        else leds_identify(led);
    } else if (!strcmp(act, "restart")) restart_soon();
    else if (!strcmp(act, "erase")) {
        if (store_erase()) restart_soon();
        else error = "Не вдалося стерти налаштування";
    } else error = "Невідома дія";
    cJSON_Delete(json);
    return error ? BAD(req, error) : httpd_resp_sendstr(req, "ok");
}

#if USE_LCD
// ==================== Привітання гостей ====================
extern const char privit_start[] asm("_binary_privit_html_start");
extern const char privit_end[] asm("_binary_privit_html_end");

static esp_err_t get_privit(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    return httpd_resp_send(req, privit_start, privit_end - privit_start);
}

static esp_err_t get_greetings(httpd_req_t *req)
{
    cJSON *json = cJSON_CreateArray();
    greeting_t g;
    for (int i = 0; store_greeting(i, &g); i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "id", g.id);
        cJSON_AddStringToObject(o, "from", g.from);
        cJSON_AddStringToObject(o, "to", g.to);
        cJSON_AddStringToObject(o, "text", g.text);
        cJSON_AddItemToArray(json, o);
    }
    return send_json(req, json);
}

static esp_err_t post_greeting(httpd_req_t *req)
{
    static int64_t next_us;  // запити обробляє одна задача
    cJSON *json = read_json_max(req, 2048);
    if (!json) return ESP_OK;
    const char *from = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "from"));
    const char *to = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "to"));
    const char *body = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "text"));
    greeting_t g = {0};
    int from_len = text_clean(g.from, sizeof(g.from), from ? from : "", NAME_CHARS);
    int body_len = text_clean(g.text, sizeof(g.text), body ? body : "", GREET_CHARS);
    text_clean(g.to, sizeof(g.to), to ? to : "", NAME_CHARS);
    cJSON_Delete(json);
    if (!from_len) return BAD(req, "Напишіть, від кого привітання");
    if (!body_len) return BAD(req, "Напишіть саме привітання");
    int64_t now = esp_timer_get_time();
    if (now < next_us) return fail(req, "429 Too Many Requests", "Хтось щойно надіслав привітання. Спробуйте за кілька секунд");
    next_us = now + 3 * 1000 * 1000;
    bool ok = store_add_greeting(&g);
    lcd_greeting(g.id);
    app_post(EV_GREETING);
    return saved(req, ok);
}

static esp_err_t post_greetings(httpd_req_t *req)
{
    cJSON *json = read_json_max(req, 256);
    if (!json) return ESP_OK;
    int id = 0;
    bool ok = read_int(json, "delete", 1, INT32_MAX, &id);
    bool clear = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(json, "clear"));
    cJSON_Delete(json);
    if (!ok || (!id && !clear)) return BAD(req, "Немає такого привітання");
    return saved(req, store_delete_greeting(clear ? 0 : id));
}
#endif

void web_init(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    cfg.max_uri_handlers = 14;
    cfg.lru_purge_enable = true;  // браузери тримають зайві з'єднання, найстаріші закриваємо
    httpd_handle_t server;
    esp_err_t err = httpd_start(&server, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Веб-сервер не запустився: %s", esp_err_to_name(err));
        return;
    }
    const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = get_index},
        {.uri = "/api/state", .method = HTTP_GET, .handler = get_state},
        {.uri = "/api/status", .method = HTTP_GET, .handler = get_status},
        {.uri = "/api/log", .method = HTTP_GET, .handler = get_log},
        {.uri = "/api/frame", .method = HTTP_GET, .handler = get_frame},
        {.uri = "/api/settings", .method = HTTP_POST, .handler = post_settings},
        {.uri = "/api/songs", .method = HTTP_POST, .handler = post_songs},
        {.uri = "/api/fortunes", .method = HTTP_POST, .handler = post_fortunes},
        {.uri = "/api/wifi", .method = HTTP_POST, .handler = post_wifi},
        {.uri = "/api/action", .method = HTTP_POST, .handler = post_action},
#if USE_LCD
        {.uri = "/privit", .method = HTTP_GET, .handler = get_privit},
        {.uri = "/api/greetings", .method = HTTP_GET, .handler = get_greetings},
        {.uri = "/api/greeting", .method = HTTP_POST, .handler = post_greeting},
        {.uri = "/api/greetings", .method = HTTP_POST, .handler = post_greetings},
#endif
    };
    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++)
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &routes[i]));
}
