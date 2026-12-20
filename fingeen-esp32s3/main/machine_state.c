#include "machine_state.h"
#include "esp_log.h"

static const char *TAG = "fingeen.machine";
static machine_state_t s_state = MACHINE_BOOT;
static bool s_commissioned = false;

const char *machine_state_name(machine_state_t state) {
    static const char *names[] = {"BOOT", "UNCOMMISSIONED", "READY", "WAIT_PAYMENT", "CHECK_RESOURCES", "PREPARING", "SERVING", "COMPLETE", "FAULT"};
    return (state >= MACHINE_BOOT && state <= MACHINE_FAULT) ? names[state] : "UNKNOWN";
}

void machine_state_init(void) {
    s_state = MACHINE_BOOT;
    s_commissioned = false;
}

machine_state_t machine_state_get(void) { return s_state; }

/* No event in this scaffold directly drives a GPIO, motor, heater, pump or validator. */
bool machine_state_outputs_permitted(void) { return false; }

esp_err_t machine_state_dispatch(machine_event_t event) {
    machine_state_t next = s_state;
    if (event == MACHINE_EVT_EMERGENCY_STOP) {
        next = MACHINE_FAULT;
    } else if (s_state == MACHINE_FAULT) {
        if (event == MACHINE_EVT_FAULT_RESET && !s_commissioned) next = MACHINE_UNCOMMISSIONED;
    } else {
        switch (s_state) {
        case MACHINE_BOOT:
            if (event == MACHINE_EVT_BOOT_CHECKED) next = MACHINE_UNCOMMISSIONED;
            break;
        case MACHINE_UNCOMMISSIONED:
            if (event == MACHINE_EVT_COMMISSIONING_APPROVED) { s_commissioned = true; next = MACHINE_READY; }
            break;
        case MACHINE_READY:
            if (event == MACHINE_EVT_START_PAYMENT) next = MACHINE_WAIT_PAYMENT;
            break;
        case MACHINE_WAIT_PAYMENT:
            if (event == MACHINE_EVT_PAYMENT_ACCEPTED) next = MACHINE_CHECK_RESOURCES;
            else if (event == MACHINE_EVT_PAYMENT_REJECTED) next = MACHINE_READY;
            break;
        case MACHINE_CHECK_RESOURCES:
            if (event == MACHINE_EVT_RESOURCES_OK) next = MACHINE_PREPARING;
            else if (event == MACHINE_EVT_RESOURCES_FAILED) next = MACHINE_FAULT;
            break;
        case MACHINE_PREPARING:
            if (event == MACHINE_EVT_PREPARATION_DONE) next = MACHINE_SERVING;
            break;
        case MACHINE_SERVING:
            if (event == MACHINE_EVT_SERVING_DONE) next = MACHINE_COMPLETE;
            break;
        case MACHINE_COMPLETE:
            if (event == MACHINE_EVT_TRANSACTION_CLOSED) next = MACHINE_READY;
            break;
        default: break;
        }
    }
    if (next == s_state) {
        ESP_LOGW(TAG, "ignored event=%d in state=%s", (int)event, machine_state_name(s_state));
        return ESP_ERR_INVALID_STATE;
    }
    ESP_LOGI(TAG, "state %s -> %s", machine_state_name(s_state), machine_state_name(next));
    s_state = next;
    return ESP_OK;
}
