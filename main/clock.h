#pragma once
#include "scenes.h"

void clock_init(void);             // час збірки + Wi-Fi і NTP, якщо задано мережу
void clock_get(moment_t *out);
