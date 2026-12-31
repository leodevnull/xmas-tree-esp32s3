// Фоторезистор: у темряві все тьмяніє, а помах рукою перемикає ефект гірлянди.
#pragma once

void light_init(void);  // помах надсилає EV_GESTURE
int  light_dim(void);   // множник яскравості, %: 100 удень, LDR_NIGHT_PCT у темряві
