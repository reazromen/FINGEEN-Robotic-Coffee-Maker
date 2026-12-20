#include <inttypes.h>
#include <stdio.h>

#include "driver/i2c_master.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_system.h"

#include "board_diag.h"

#define BOARD_I2C_SDA GPIO_NUM_11
#define BOARD_I2C_SCL GPIO_NUM_10

static const char *TAG = "fingeen.board";

static void log_memory_and_chip(void)
{
    esp_chip_info_t chip = {0};
    esp_chip_info(&chip);

    uint32_t flash_bytes = 0;
    const esp_err_t flash_err = esp_flash_get_size(NULL, &flash_bytes);
    const size_t psram_bytes = esp_psram_get_size();

    ESP_LOGI(TAG, "Target profile: Waveshare ESP32-S3-AUDIO-Board (ESP32-S3R8)");
    ESP_LOGI(TAG, "Chip model=%d revision=%d cores=%d features=0x%" PRIx32,
             chip.model, chip.revision, chip.cores, chip.features);

    if (flash_err == ESP_OK) {
        ESP_LOGI(TAG, "Detected flash: %" PRIu32 " bytes (%" PRIu32 " MiB); board reference: 16 MiB",
                 flash_bytes, flash_bytes / (1024U * 1024U));
    } else {
        ESP_LOGE(TAG, "Could not read flash size: %s", esp_err_to_name(flash_err));
    }

    ESP_LOGI(TAG, "Detected PSRAM: %u bytes (%u MiB); board reference: 8 MiB",
             (unsigned)psram_bytes, (unsigned)(psram_bytes / (1024U * 1024U)));
    ESP_LOGI(TAG, "Free internal heap: %u bytes", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    ESP_LOGI(TAG, "Free 8-bit heap: %u bytes", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
}

static void scan_board_i2c(void)
{
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = BOARD_I2C_SDA,
        .scl_io_num = BOARD_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .intr_priority = 0,
        .trans_queue_depth = 0,
        .flags.enable_internal_pullup = true,
    };

    i2c_master_bus_handle_t bus = NULL;
    esp_err_t err = i2c_new_master_bus(&bus_config, &bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus init failed on SDA=%d SCL=%d: %s",
                 BOARD_I2C_SDA, BOARD_I2C_SCL, esp_err_to_name(err));
        return;
    }

    ESP_LOGI(TAG, "Scanning board I2C bus (SDA=GPIO%d, SCL=GPIO%d)...",
             BOARD_I2C_SDA, BOARD_I2C_SCL);

    unsigned found = 0;
    for (uint8_t address = 0x08; address <= 0x77; ++address) {
        if (i2c_master_probe(bus, address, 30) == ESP_OK) {
            ESP_LOGI(TAG, "I2C device ACK at 0x%02X", address);
            ++found;
        }
    }

    if (found == 0) {
        ESP_LOGW(TAG, "No I2C devices ACKed. Check board revision, power and SDA/SCL.");
    } else {
        ESP_LOGI(TAG, "I2C scan complete: %u device(s) found", found);
    }

    const esp_err_t del_err = i2c_del_master_bus(bus);
    if (del_err != ESP_OK) {
        ESP_LOGW(TAG, "I2C bus cleanup: %s", esp_err_to_name(del_err));
    }
}

void fingeen_board_diag_run(void)
{
    ESP_LOGI(TAG, "========== FINGEEN BOARD BRING-UP ==========");
    log_memory_and_chip();

    ESP_LOGI(TAG, "Audio codec wiring reference: ES8311 + ES7210");
    ESP_LOGI(TAG, "I2C: SDA=GPIO11 SCL=GPIO10");
    ESP_LOGI(TAG, "I2S: MCLK=GPIO12 BCLK=GPIO13 LRCK=GPIO14");
    ESP_LOGI(TAG, "I2S speaker DOUT=GPIO16, microphone DIN=GPIO15");
    ESP_LOGI(TAG, "PA enable is via TCA9555 expander EXIO8; amplifier stays disabled.");
    ESP_LOGI(TAG, "No I2S, amplifier or machine actuator output is enabled. The RGB ring is initialized separately and stays dark until a USB LED test command arrives.");

    scan_board_i2c();
    ESP_LOGI(TAG, "========== BOARD BRING-UP COMPLETE ==========");
}
