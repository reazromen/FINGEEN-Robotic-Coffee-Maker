#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "board_diag.h"
#include "machine_state.h"

static const char *TAG = "fingeen.boot";

void app_main(void)
{
    machine_state_init();

    ESP_LOGI(TAG, "FINGEEN Robotic Coffee Maker firmware starting");
    ESP_LOGI(TAG, "Firmware profile: waveshare-esp32-s3-audio-board / bring-up 0.1.1");

    /* Board-level diagnostics only: no machine actuator or power-stage control. */
    fingeen_board_diag_run();

    (void)machine_state_dispatch(MACHINE_EVT_BOOT_CHECKED);
    ESP_LOGI(TAG, "Machine state=%s outputs_permitted=%s",
             machine_state_name(machine_state_get()),
             machine_state_outputs_permitted() ? "yes" : "no");

    ESP_LOGW(TAG, "SAFE MODE: heater, pump, robot arm, validator and all actuator outputs remain disabled.");

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
