idf_component_register(SRCS "main.c" "gfx.c" "scenes.c" "rtttl.c" "music.c" "leds.c" "clock.c"
                       PRIV_REQUIRES esp_lcd esp_driver_i2c esp_driver_gpio esp_driver_ledc
                                     esp_wifi esp_netif esp_event esp_timer nvs_flash)
