// SPDX-License-Identifier: AGPL-3.0-or-later
// Exercise the production mount lifecycle with an in-memory driver double.
#include "cardputer_adv.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { SPI2_HOST = 1, SPI_DMA_CH_AUTO, GPIO_NUM_12 = 12, ESP_OK = 0,
       FF_VOLUMES = 3, FS_FAT32 = 3, FR_OK = 0 };
typedef unsigned char BYTE;
typedef char TCHAR;
typedef uint32_t DWORD;
typedef void *TaskHandle_t;
typedef struct { int fs_type; } FATFS;
typedef struct { int slot; } sdmmc_host_t;
typedef struct { int host_id, gpio_cs; } sdspi_device_config_t;
typedef struct { int mosi_io_num, sclk_io_num, miso_io_num, quadwp_io_num, quadhd_io_num,
                     max_transfer_sz; } spi_bus_config_t;
typedef struct { bool format_if_mount_failed, disk_status_check_enable; int max_files; }
    esp_vfs_fat_mount_config_t;
typedef int sdmmc_card_t;
#define SDSPI_HOST_DEFAULT() {0}
#define SDSPI_DEVICE_CONFIG_DEFAULT() {0}
static int task, other, media, bus_active, mounted_count, fail_mount, fail_release;
static DWORD clusters = 1;
static FATFS volume = {FS_FAT32};
static TaskHandle_t current = &task;
static TaskHandle_t xTaskGetCurrentTaskHandle(void) { return current; }
static int spi_bus_initialize(int host, const spi_bus_config_t *b, int dma)
{
    assert(host == SPI2_HOST && dma == SPI_DMA_CH_AUTO && !bus_active);
    assert(b->mosi_io_num == 14 && b->sclk_io_num == 40 && b->miso_io_num == 39);
    bus_active = 1;
    return ESP_OK;
}
static int spi_bus_free(int host)
{
    assert(host == SPI2_HOST && bus_active && !mounted_count);
    bus_active = 0;
    return ESP_OK;
}
static int esp_vfs_fat_sdspi_mount(const char *path, const sdmmc_host_t *h,
    const sdspi_device_config_t *s, const esp_vfs_fat_mount_config_t *cfg, sdmmc_card_t **out)
{
    assert(!strcmp(path, "/sd") && h->slot == SPI2_HOST && s->host_id == SPI2_HOST);
    assert(s->gpio_cs == 12 && !cfg->format_if_mount_failed && cfg->disk_status_check_enable);
    if (fail_mount) return -1;
    *out = &media;
    ++mounted_count;
    return ESP_OK;
}
static int esp_vfs_fat_sdcard_unmount(const char *path, sdmmc_card_t *m)
{
    assert(!strcmp(path, "/sd") && m == &media && mounted_count == 1);
    --mounted_count;
    return fail_release;
}
static BYTE ff_diskio_get_pdrv_card(sdmmc_card_t *m) { assert(m == &media); return 2; }
static int f_getfree(const TCHAR *path, DWORD *free_count, FATFS **fs)
{
    assert(!strcmp(path, "2:"));
    *fs = &volume;
    *free_count = clusters;
    return FR_OK;
}
#include "../storage.c"

int main(void)
{
    assert(!adv_sd_unmount(true));
    fail_mount = 1;
    assert(!adv_sd_mount() && adv_sd_status() == ADV_SD_UNAVAILABLE && !bus_active);
    fail_mount = 0;
    volume.fs_type = 2;
    assert(!adv_sd_mount() && adv_sd_status() == ADV_SD_UNSUPPORTED && !bus_active);
    volume.fs_type = FS_FAT32;
    clusters = 0;
    assert(!adv_sd_mount() && adv_sd_status() == ADV_SD_FULL && !bus_active);
    clusters = 1;
    assert(adv_sd_mount() && !adv_sd_mount());
    current = &other;
    assert(!adv_sd_unmount(true) && mounted_count == 1);
    current = &task;
    adv_sd_fault(true);
    assert(adv_sd_status() == ADV_SD_FULL && !adv_sd_mount());
    assert(!adv_sd_unmount(true) && !bus_active);
    assert(adv_sd_mount() && !adv_sd_unmount(false) && adv_sd_status() == ADV_SD_ERROR);
    assert(adv_sd_mount() && adv_sd_unmount(true) && adv_sd_status() == ADV_SD_EJECTED);
    fail_release = 1;
    assert(adv_sd_mount() && !adv_sd_unmount(true) && adv_sd_status() == ADV_SD_ERROR);
    assert(!adv_sd_mount() && !bus_active);
    puts("PASS: mock SD no-format, drive lookup, failure cleanup, owner, fault, eject, lockout");
}
