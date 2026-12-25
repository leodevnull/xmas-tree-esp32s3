#include "weblog.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static SemaphoreHandle_t s_lock;
static vprintf_like_t s_serial;    // звичайний вивід у послідовний порт
static char s_ring[WEBLOG_SIZE];
static uint32_t s_total;           // скільки байтів записано від запуску

static int log_vprintf(const char *fmt, va_list args)
{
    // Буфер спільний, а не на стеку: журнал пишуть і задачі з малим стеком
    static char line[384];
    va_list copy;
    va_copy(copy, args);
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) == pdTRUE) {
        int n = vsnprintf(line, sizeof(line), fmt, copy);
        if (n >= (int)sizeof(line)) {
            n = sizeof(line) - 1;
            line[n - 1] = '\n';
        }
        for (int i = 0; i < n; i++) s_ring[s_total++ % WEBLOG_SIZE] = line[i];
        xSemaphoreGive(s_lock);
    }
    va_end(copy);
    return s_serial(fmt, args);
}

void weblog_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    s_serial = esp_log_set_vprintf(log_vprintf);
}

size_t weblog_read(uint32_t *from, char out[WEBLOG_SIZE])
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    uint32_t pos = *from;
    if (pos > s_total) pos = 0;  // плата перезавантажилася, а сторінка пам'ятає старе місце
    if (s_total - pos > WEBLOG_SIZE) pos = s_total - WEBLOG_SIZE;
    size_t n = 0;
    while (pos < s_total) out[n++] = s_ring[pos++ % WEBLOG_SIZE];
    *from = pos;
    xSemaphoreGive(s_lock);
    return n;
}
