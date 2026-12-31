idf_component_register(SRCS "main.c" "gfx.c" "scenes.c" "rtttl.c" "music.c" "leds.c" "hc595.c" "clock.c"
                            "store.c" "net.c" "web.c" "weblog.c" "star.c" "light.c" "detect.c" "mic.c" "spectrum.c" "lcd.c" "text.c"
                       EMBED_FILES "web/index.html" "web/privit.html"
                       PRIV_REQUIRES esp_lcd esp_driver_i2c esp_driver_gpio esp_driver_ledc esp_driver_gptimer
                                     esp_driver_touch_sens esp_adc esp_driver_i2s esp_driver_spi
                                     esp_wifi esp_netif esp_event esp_timer nvs_flash
                                     esp_http_server esp_app_format bootloader_support)
