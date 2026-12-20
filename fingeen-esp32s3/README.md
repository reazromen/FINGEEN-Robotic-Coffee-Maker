# FINGEEN ESP32-S3 Firmware Scaffold

This is the isolated FINGEEN controller application scaffold. The upstream OpenColibri ESP32/Necta implementation remains available at the repository root for reference; it is **not** assumed to be electrically compatible with the FINGEEN machine.

## Target

- MCU family: ESP32-S3 (confirm exact module, flash and PSRAM before release)
- Framework: ESP-IDF
- Initial project default: ESP32-S3, 8 MB flash profile (provisional; change to match the selected module)

## Safety boundary

This scaffold deliberately has no GPIO assignments and no actuator drivers. `machine_state_outputs_permitted()` always returns `false`. It does not accept real payment, move a robot, switch a heater, run a pump or dispense ingredients. `MACHINE_UNCOMMISSIONED` is the boot state after the basic software boot check. Commissioning approval must not be wired to a public API; it must be a future service-only procedure after hardware and safety verification.

Before actuator integration, document and review: exact board/module, pin map, voltage domains, motor-driver enable polarity, independent emergency-stop chain, thermal cut-out, water/boiler interlocks, cup detection, validator electrical interface, and safe power-up/down behavior.

## Build

```bash
. "$IDF_PATH/export.sh"
idf.py -C fingeen-esp32s3 set-target esp32s3
idf.py -C fingeen-esp32s3 build
```

The root OpenColibri project is upstream reference firmware for a classic ESP32 and a Necta Colibri-specific board. Do not flash it to an ESP32-S3 or FINGEEN prototype without a reviewed port and verified hardware map.
