// SPDX-License-Identifier: AGPL-3.0-or-later
#include "logic.h"
#include <stdatomic.h>
#include "esp_attr.h"
#include "driver/gpio.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static DMA_ATTR uint16_t pixels[ADV_ROWS * ADV_WIDTH];
_Static_assert(sizeof pixels == 5760, "strip budget");
static esp_lcd_panel_handle_t panel;
static SemaphoreHandle_t complete;
static atomic_bool ready;

static bool color_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *ctx)
{
    (void)io;
    (void)event;
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(ctx, &wake);
    return wake == pdTRUE;
}

bool adv_display_start(void)
{
    const spi_bus_config_t bus = {
        .mosi_io_num = 35, .sclk_io_num = 36, .miso_io_num = -1,
        .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = sizeof pixels
    };
    const gpio_config_t light = {.pin_bit_mask = 1ULL << 38, .mode = GPIO_MODE_OUTPUT};
    if (gpio_config(&light) != ESP_OK || gpio_set_level(GPIO_NUM_38, 0) != ESP_OK)
        return false;
    complete = xSemaphoreCreateBinary();
    if (!complete) return false;
    if (spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) goto fail;
    esp_lcd_panel_io_handle_t io = NULL;
    const esp_lcd_panel_io_spi_config_t spi = {
        .cs_gpio_num = GPIO_NUM_37, .dc_gpio_num = GPIO_NUM_34,
        .spi_mode = 0, .pclk_hz = 40000000, .trans_queue_depth = 1,
        .lcd_cmd_bits = 8, .lcd_param_bits = 8,
        .on_color_trans_done = color_done, .user_ctx = complete
    };
    const esp_lcd_panel_dev_config_t dev = {
        .reset_gpio_num = GPIO_NUM_33, .bits_per_pixel = 16,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB, .data_endian = LCD_RGB_DATA_ENDIAN_LITTLE
    };
    if (esp_lcd_new_panel_io_spi(SPI3_HOST, &spi, &io) != ESP_OK) goto free_spi;
    if (esp_lcd_new_panel_st7789(io, &dev, &panel) != ESP_OK) goto free_io;
    if (esp_lcd_panel_reset(panel) != ESP_OK || esp_lcd_panel_init(panel) != ESP_OK ||
        esp_lcd_panel_invert_color(panel, true) != ESP_OK ||
        esp_lcd_panel_swap_xy(panel, true) != ESP_OK ||
        esp_lcd_panel_mirror(panel, true, false) != ESP_OK ||
        esp_lcd_panel_set_gap(panel, 40, 53) != ESP_OK ||
        esp_lcd_panel_disp_on_off(panel, true) != ESP_OK ||
        gpio_set_level(GPIO_NUM_38, 1) != ESP_OK) {
        esp_lcd_panel_del(panel);
        goto free_io;
    }
    ready = true;
    return true;
free_io:
    esp_lcd_panel_io_del(io);
free_spi:
    spi_bus_free(SPI3_HOST);
fail:
    vSemaphoreDelete(complete);
    return false;
}

bool adv_display_ready(void) { return ready; }
uint16_t *adv_strip(void) { return ready ? pixels : NULL; }

bool adv_present(int y, int rows)
{
    if (!ready || !adv_valid_strip(y, rows)) return false;
    if (esp_lcd_panel_draw_bitmap(panel, 0, y, ADV_WIDTH, y + rows, pixels) != ESP_OK ||
        xSemaphoreTake(complete, pdMS_TO_TICKS(100) + 1) != pdTRUE) {
        // A timed-out DMA may still own pixels. Quarantine until reboot.
        ready = false;
        return false;
    }
    return true;
}
