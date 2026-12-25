// Wi-Fi: домашня мережа, а якщо її немає, то власна точка доступу плати.
#pragma once
#include <stdbool.h>

#include "config.h"

typedef struct {
    bool connected;         // у домашній мережі
    bool ap;                // працює власна точка доступу
    char ssid[33];          // домашня мережа, порожньо, якщо не задано
    char ip[16];
    char ap_password[9];
} net_info_t;

void net_init(void);
void net_get(net_info_t *out);
int  net_rssi(void);        // рівень сигналу, дБм; 0, якщо не підключено
