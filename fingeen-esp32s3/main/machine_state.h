#pragma once
#include <stdbool.h>
#include "esp_err.h"

typedef enum {
    MACHINE_BOOT = 0,
    MACHINE_UNCOMMISSIONED,
    MACHINE_READY,
    MACHINE_WAIT_PAYMENT,
    MACHINE_CHECK_RESOURCES,
    MACHINE_PREPARING,
    MACHINE_SERVING,
    MACHINE_COMPLETE,
    MACHINE_FAULT
} machine_state_t;

typedef enum {
    MACHINE_EVT_BOOT_CHECKED = 0,
    MACHINE_EVT_COMMISSIONING_APPROVED,
    MACHINE_EVT_START_PAYMENT,
    MACHINE_EVT_PAYMENT_ACCEPTED,
    MACHINE_EVT_PAYMENT_REJECTED,
    MACHINE_EVT_RESOURCES_OK,
    MACHINE_EVT_RESOURCES_FAILED,
    MACHINE_EVT_PREPARATION_DONE,
    MACHINE_EVT_SERVING_DONE,
    MACHINE_EVT_TRANSACTION_CLOSED,
    MACHINE_EVT_EMERGENCY_STOP,
    MACHINE_EVT_FAULT_RESET
} machine_event_t;

void machine_state_init(void);
machine_state_t machine_state_get(void);
esp_err_t machine_state_dispatch(machine_event_t event);
const char *machine_state_name(machine_state_t state);
bool machine_state_outputs_permitted(void);
