// SPDX-License-Identifier: AGPL-3.0-or-later
#include "logic.h"
#include "sdkconfig.h"
#include "esp_attr.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) || !defined(CONFIG_ESPTOOLPY_FLASHSIZE_8MB)
#error "PocketLTE Cardputer-Adv requires ESP32-S3 and 8 MB flash"
#endif
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdatomic.h>

static portMUX_TYPE guard = portMUX_INITIALIZER_UNLOCKED;
static adv_input_t input;
static atomic_bool started, probe;
static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t tca;
static TaskHandle_t worker;
enum { TIMEOUT_MS = 10 };

int64_t adv_now_us(void) { return esp_timer_get_time(); }

adv_status_t adv_status(void)
{
    portENTER_CRITICAL(&guard);
    adv_status_t copy = input.status;
    portEXIT_CRITICAL(&guard);
    copy.sd = adv_sd_status();
    copy.lcd = adv_display_ready();
    return copy;
}

bool adv_poll(adv_edge_t *out)
{
    portENTER_CRITICAL(&guard);
    bool ok = adv_next(&input, out);
    portEXIT_CRITICAL(&guard);
    return ok;
}

bool adv_take_stop(void)
{
    portENTER_CRITICAL(&guard);
    bool stop = input.stop;
    input.stop = false;
    portEXIT_CRITICAL(&guard);
    return stop;
}

void adv_screen_changed(void)
{
    portENTER_CRITICAL(&guard);
    adv_change(&input);
    portEXIT_CRITICAL(&guard);
}

static bool read8(uint8_t reg, uint8_t *v)
{
    return i2c_master_transmit_receive(tca, &reg, 1, v, 1, TIMEOUT_MS) == ESP_OK;
}

static bool write8(uint8_t reg, uint8_t v)
{
    uint8_t msg[] = {reg, v};
    return i2c_master_transmit(tca, msg, sizeof msg, TIMEOUT_MS) == ESP_OK;
}

static bool configure(void)
{
    uint8_t n, ignored;
    if (!write8(1, 0) || !write8(0x1d, 0x7f) || !write8(0x1e, 0xff) ||
        !write8(0x1f, 0) || !read8(3, &n)) return false;
    n &= 15;
    if (n > ADV_FIFO) return false;
    for (unsigned i = 0; i < n; ++i)
        if (!read8(4, &ignored)) return false;
    // Enable key and FIFO overflow IRQs. Verify configuration before use.
    return write8(2, 0x1f) && write8(1, 9) && read8(1, &n) && n == 9;
}

static void IRAM_ATTR wake(void *arg)
{
    BaseType_t yield = pdFALSE;
    vTaskNotifyGiveFromISR((TaskHandle_t)arg, &yield);
    if (yield) portYIELD_FROM_ISR();
}

void adv_probe_imu(void) { probe = true; }

static bool add_device(uint8_t address, i2c_master_dev_handle_t *dev)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = address,
        .scl_speed_hz = 400000
    };
    return i2c_master_bus_add_device(bus, &cfg, dev) == ESP_OK;
}

static void identify_imu(void)
{
    bool found = false;
    for (unsigned addr = 0x68; addr <= 0x69 && !found; ++addr) {
        if (!gpio_get_level(GPIO_NUM_11)) {
            probe = true;
            return;
        }
        i2c_master_dev_handle_t dev;
        if (!add_device(addr, &dev)) break;
        uint8_t reg = 0, id;
        found = i2c_master_transmit_receive(dev, &reg, 1, &id, 1, TIMEOUT_MS) == ESP_OK
                && id == 0x24;
        i2c_master_bus_rm_device(dev);
    }
    portENTER_CRITICAL(&guard);
    input.status.imu_identified = found;
    portEXIT_CRITICAL(&guard);
}

static void keyboard_task(void *arg)
{
    (void)arg;
    bool configured = false;
    for (;;) {
        adv_batch_t batch = {0};
        if (!configured) configured = configure();
        adv_result_t result = configured ? adv_drain(&batch, read8, write8) : IO_ERROR;
        bool low = !gpio_get_level(GPIO_NUM_11);
        int64_t now = adv_now_us();
        portENTER_CRITICAL(&guard);
        adv_accept(&input, result, &batch, low, now);
        configured = input.status.keyboard;
        portEXIT_CRITICAL(&guard);
        if (!configured) {
            if (result == IO_ERROR) i2c_master_bus_reset(bus);
            vTaskDelay(pdMS_TO_TICKS(100) + 1);
            continue;
        }
        if (!low && !batch.count && atomic_exchange(&probe, false)) identify_imu();
        // Catch lost interrupts, events arriving during ACK and a stuck line.
        ulTaskNotifyTake(pdTRUE, low ? 1 : pdMS_TO_TICKS(20) + 1);
    }
}

bool adv_init(void)
{
    if (atomic_exchange(&started, true)) return false;
    bool lcd = adv_display_start();
    const gpio_config_t pin = {
        .pin_bit_mask = 1ULL << 11, .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_NEGEDGE
    };
    const i2c_master_bus_config_t cfg = {
        .i2c_port = 1, .sda_io_num = GPIO_NUM_8, .scl_io_num = GPIO_NUM_9,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = 1
    };
    if (gpio_config(&pin) != ESP_OK || i2c_new_master_bus(&cfg, &bus) != ESP_OK ||
        !add_device(0x34, &tca) ||
        xTaskCreate(keyboard_task, "adv_keys", 4096, NULL, 5, &worker) != pdPASS)
        return false;
    esp_err_t err = gpio_install_isr_service(0);
    bool irq = (err == ESP_OK || err == ESP_ERR_INVALID_STATE) &&
               gpio_isr_handler_add(GPIO_NUM_11, wake, worker) == ESP_OK;
    portENTER_CRITICAL(&guard);
    input.status.irq = irq;
    portEXIT_CRITICAL(&guard);
    return lcd;
}

int adv_adc_pin_mv(void)
{
    adc_oneshot_unit_handle_t unit;
    const adc_oneshot_unit_init_cfg_t cfg = {.unit_id = ADC_UNIT_1};
    const adc_oneshot_chan_cfg_t chan = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    const adc_cali_curve_fitting_config_t cal = {
        .unit_id = ADC_UNIT_1, .chan = ADC_CHANNEL_9, .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT
    };
    if (adc_oneshot_new_unit(&cfg, &unit) != ESP_OK) return -1;
    adc_cali_handle_t handle;
    int answer = -1;
    if (adc_oneshot_config_channel(unit, ADC_CHANNEL_9, &chan) == ESP_OK &&
        adc_cali_create_scheme_curve_fitting(&cal, &handle) == ESP_OK) {
        int sum = 0, lo = 4096, hi = 0;
        for (int i = 0; i < 10; ++i) {
            int raw, mv;
            if (adc_oneshot_read(unit, ADC_CHANNEL_9, &raw) != ESP_OK || raw <= 0 || raw >= 4095 ||
                adc_cali_raw_to_voltage(handle, raw, &mv) != ESP_OK || mv <= 0 || mv >= 4096)
                break;
            if (mv < lo) lo = mv;
            if (mv > hi) hi = mv;
            sum += mv;
            if (i == 9) answer = (sum - lo - hi + 4) / 8;
        }
        adc_cali_delete_scheme_curve_fitting(handle);
    }
    adc_oneshot_del_unit(unit);
    return answer;
}
