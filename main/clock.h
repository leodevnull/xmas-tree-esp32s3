#pragma once
#include "scenes.h"

void clock_init(void);             // часовий пояс і час збірки
void clock_sync_start(void);       // точний час з інтернету; кликати після esp_netif_init
void clock_get(moment_t *out);
