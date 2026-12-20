# SPDX-License-Identifier: AGPL-3.0-or-later
idf_component_register(SRCS "logic.c" "board.c" "storage.c" "display.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_sdspi
                  esp_lcd esp_adc esp_timer fatfs sdmmc
    REQUIRED_IDF_TARGETS esp32s3)
