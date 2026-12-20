#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "board_diag.h"
#include "hardware_link.h"
#include "machine_state.h"

static const char *TAG = "fingeen.boot";

void app_main(void)
{
    machine_state_init();

    ESP_LOGI(TAG, "FINGEEN Robotic Coffee Maker firmware starting");
    ESP_LOGI(TAG, "Firmware profile: waveshare-esp32-s3-audio-board / USB hardware link 0.2.0");

    /* Board-level memory and I2C diagnostics. No audio power amplifier or machine actuators. */
    fingeen_board_diag_run();

    esp_err_t link_err = fingeen_hardware_link_init();
    if (link_err == ESP_OK) {
        fingeen_hardware_link_start();
    } else {
        ESP_LOGE(TAG, "Hardware link init failed: %s", esp_err_to_name(link_err));
    }

    (void)machine_state_dispatch(MACHINE_EVT_BOOT_CHECKED);
    ESP_LOGI(TAG, "Machine state=%s outputs_permitted=%s",
             machine_state_name(machine_state_get()),
             machine_state_outputs_permitted() ? "yes" : "no");

    ESP_LOGW(TAG, "SAFE MODE: heater, pump, robot arm, validator, servo outputs and audio amplifier remain disabled.");

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
