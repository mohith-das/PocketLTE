// SPDX-License-Identifier: AGPL-3.0-or-later
#include "logic.h"
#include <stdatomic.h>
#include "driver/spi_master.h"
#include "esp_vfs_fat.h"
#include "diskio_sdmmc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static atomic_int state = ADV_SD_UNMOUNTED;
static sdmmc_card_t *card;
static TaskHandle_t owner;
static bool locked_out;

adv_sd_t adv_sd_status(void) { return (adv_sd_t)atomic_load(&state); }

static bool release_card(void)
{
    // IDF may free the card before reporting a VFS unregister failure.
    bool ok = !card || esp_vfs_fat_sdcard_unmount(ADV_MOUNT, card) == ESP_OK;
    card = NULL;
    owner = NULL;
    if (spi_bus_free(SPI2_HOST) != ESP_OK) ok = false;
    if (!ok) locked_out = true;
    return ok;
}

bool adv_sd_mount(void)
{
    int old = atomic_load(&state);
    if (old == ADV_SD_BUSY || old == ADV_SD_READY ||
        !atomic_compare_exchange_strong(&state, &old, ADV_SD_BUSY)) return false;
    if (locked_out || card) {
        state = old;
        return false;
    }
    const spi_bus_config_t bus = {
        .mosi_io_num = 14, .sclk_io_num = 40, .miso_io_num = 39,
        .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 4096
    };
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) {
        state = ADV_SD_ERROR;
        return false;
    }
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    host.slot = SPI2_HOST;
    slot.host_id = SPI2_HOST;
    slot.gpio_cs = GPIO_NUM_12;
    const esp_vfs_fat_mount_config_t cfg = {
        .format_if_mount_failed = false, .max_files = 4, .disk_status_check_enable = true
    };
    sdmmc_card_t *mounted = NULL;
    if (esp_vfs_fat_sdspi_mount(ADV_MOUNT, &host, &slot, &cfg, &mounted) != ESP_OK) {
        state = release_card() ? ADV_SD_UNAVAILABLE : ADV_SD_ERROR;
        return false;
    }
    card = mounted;
    BYTE drive = ff_diskio_get_pdrv_card(card);
    TCHAR path[] = {'0' + drive, ':', 0};
    DWORD free_clusters = 0;
    FATFS *fs = NULL;
    bool readable = drive < FF_VOLUMES && drive < 10 &&
                    f_getfree(path, &free_clusters, &fs) == FR_OK && fs;
    adv_sd_t result = adv_check_volume(readable, fs && fs->fs_type == FS_FAT32, free_clusters);
    if (result != ADV_SD_READY) {
        state = release_card() ? result : ADV_SD_ERROR;
        return false;
    }
    owner = xTaskGetCurrentTaskHandle();
    state = ADV_SD_READY;
    return true;
}

void adv_sd_fault(bool full)
{
    int old = ADV_SD_READY;
    atomic_compare_exchange_strong(&state, &old, full ? ADV_SD_FULL : ADV_SD_ERROR);
}

bool adv_sd_unmount(bool clean)
{
    int old = atomic_load(&state);
    if (old == ADV_SD_BUSY || !atomic_compare_exchange_strong(&state, &old, ADV_SD_BUSY))
        return false;
    if (!card || owner != xTaskGetCurrentTaskHandle()) {
        state = old;
        return false;
    }
    bool ok = release_card() && clean && old == ADV_SD_READY;
    state = ok ? ADV_SD_EJECTED : ADV_SD_ERROR;
    return ok;
}
