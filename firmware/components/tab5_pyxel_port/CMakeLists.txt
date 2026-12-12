idf_component_register(
    SRCS "tab5_board.c" "pyxel_port.c" "posix_stubs.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "."
    REQUIRES esp_lcd esp_driver_i2c esp_driver_i2s
    PRIV_REQUIRES esp_driver_ppa esp_driver_ledc esp_driver_gpio esp_timer esp_mm
                  esp_lcd_ili9881c esp_lcd_st7123 esp_lcd_st7121
                  esp_lcd_touch esp_lcd_touch_gt911 esp_lcd_touch_st7123 esp_codec_dev nvs_flash)
