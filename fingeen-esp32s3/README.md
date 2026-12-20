# FINGEEN ESP32-S3-AUDIO-Board Firmware Bring-up

Target board: **Waveshare ESP32-S3-AUDIO-Board** (SKU 32184 / 32185), using the ESP32-S3R8.

## Verified board profile

- SoC: ESP32-S3R8, dual core, up to 240 MHz
- Flash: 16 MB
- PSRAM: 8 MB, octal
- Audio codecs: ES8311 speaker codec + ES7210 microphone ADC
- I2C: SDA GPIO11, SCL GPIO10
- I2S: MCLK GPIO12, BCLK GPIO13, LRCK GPIO14
- Speaker data out: GPIO16
- Microphone data in: GPIO15
- Amplifier enable: TCA9555 GPIO expander EXIO8
- RGB ring: GPIO38
- Native USB Serial/JTAG console enabled

Use ESP-IDF **v5.5.1 or newer**. The CI build is pinned to v5.5.2 to match the Waveshare guide.

Firmware build ID: `0.1.2-waveshare-bring-up`.

## First flash goal

The first image is a diagnostic / board bring-up firmware. It logs:
- ESP32-S3 chip information
- detected flash and PSRAM sizes
- free internal and 8-bit heap
- I2C device addresses found on the board bus (ES8311, ES7210, TCA9555 and RTC should be investigated against the actual scan results)

It does **not** initialize audio playback/recording, enable the audio power amplifier, drive RGB LEDs, connect Wi-Fi, or activate payment, heater, pump, robot-arm or any actuator. The machine state machine remains uncommissioned and `machine_state_outputs_permitted()` is hard-coded to return false.

The I2S mapping is documented for the next audio bring-up phase. The TCA9555 EXIO8 amplifier-enable line must remain low until audio and electrical checks have been completed.

## Flash layout

A 16 MB partition layout reserves:
- NVS
- OTA metadata
- PHY init data
- 4 MB factory app slot
- 4 MB OTA slot A
- 4 MB OTA slot B
- 3.875 MB SPIFFS data area

The flash layout is for the FINGEEN board profile; do not use this image on a different ESP32-S3 board without checking flash/PSRAM and partition compatibility.

## Build locally

Install ESP-IDF v5.5.1 or newer and export the environment.

```bash
cd fingeen-esp32s3
idf.py set-target esp32s3
idf.py build
```

## Flash and open serial monitor

Connect the board directly through its USB-C data port. On Linux, the USB Serial/JTAG interface normally appears as `/dev/ttyACM0` (the actual index may differ).

```bash
idf.py -p /dev/ttyACM0 flash monitor
```

Windows example:

```powershell
idf.py -p COM5 flash monitor
```

Replace the port with the actual device shown by your operating system. If auto-download does not start, hold BOOT, tap RESET, release RESET, then release BOOT and retry.

Expected serial log includes the detected 16 MB flash, approximately 8 MB PSRAM, I2C ACK addresses, and `outputs_permitted=no`.

Do not use `erase-flash` for the first attempt unless specifically troubleshooting a partition-table/bootloader mismatch. It removes all stored flash data.

## Audio phase after first boot

After confirming the memory and I2C scan, add the ES8311 + ES7210 codec drivers with the board's I2S pins. Only then perform a low-volume speaker test with the amplifier enable explicitly controlled through TCA9555 EXIO8. Keep the physical machine actuators disconnected during this phase.

## CI artifact

The GitHub Actions workflow builds with ESP-IDF v5.5.2 and packages a merged flash image plus component binaries and a SHA-256 manifest. The merged image contains its flash offsets; follow the artifact README before using it with `esptool.py`.
