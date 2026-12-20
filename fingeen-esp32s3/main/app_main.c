#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "machine_state.h"

static const char *TAG = "fingeen.boot";

void app_main(void) {
    machine_state_init();
    ESP_LOGI(TAG, "FINGEEN Robotic Coffee Maker firmware scaffold starting");
    ESP_LOGW(TAG, "SAFE SCAFFOLD: hardware drivers and GPIO map are not commissioned");
    ESP_LOGW(TAG, "Actuator outputs are hard-disabled; do not connect loads to this build");
    (void)machine_state_dispatch(MACHINE_EVT_BOOT_CHECKED);
    ESP_LOGI(TAG, "controller state=%s outputs_permitted=%s",
             machine_state_name(machine_state_get()),
             machine_state_outputs_permitted() ? "yes" : "no");
    for (;;) vTaskDelay(pdMS_TO_TICKS(5000));
}
