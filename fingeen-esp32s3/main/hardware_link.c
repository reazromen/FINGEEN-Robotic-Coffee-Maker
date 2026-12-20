#include <ctype.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "led_strip_rmt.h"

#include "hardware_link.h"

#define BOARD_I2C_SDA GPIO_NUM_11
#define BOARD_I2C_SCL GPIO_NUM_10
#define BOARD_RGB_GPIO GPIO_NUM_38
#define BOARD_RGB_COUNT 7
#define SERIAL_LINE_MAX 128
#define LED_BRIGHTNESS_LIMIT 48

static const char *TAG = "fingeen.hwlink";
static i2c_master_bus_handle_t s_i2c_bus;
static led_strip_handle_t s_led_strip;
static bool s_i2c_ready;

static void send_hello(void);
static void send_status(void);
static void scan_i2c(void);
static void handle_command(char *line);

static void send_line_prefix(void)
{
    printf("@@");
}

static void set_led_pixel(uint32_t index, int red, int green, int blue)
{
    if (!s_led_strip || index >= BOARD_RGB_COUNT) {
        return;
    }
    if (red < 0) red = 0;
    if (green < 0) green = 0;
    if (blue < 0) blue = 0;
    if (red > LED_BRIGHTNESS_LIMIT) red = LED_BRIGHTNESS_LIMIT;
    if (green > LED_BRIGHTNESS_LIMIT) green = LED_BRIGHTNESS_LIMIT;
    if (blue > LED_BRIGHTNESS_LIMIT) blue = LED_BRIGHTNESS_LIMIT;

    (void)led_strip_set_pixel(s_led_strip, index,
                              (uint32_t)red, (uint32_t)green, (uint32_t)blue);
}

static void set_led_all(int red, int green, int blue)
{
    for (uint32_t i = 0; i < BOARD_RGB_COUNT; ++i) {
        set_led_pixel(i, red, green, blue);
    }
    if (s_led_strip) {
        (void)led_strip_refresh(s_led_strip);
    }
}

static unsigned collect_i2c_addresses(uint8_t *addresses, unsigned capacity)
{
    if (!s_i2c_ready || !s_i2c_bus) {
        return 0;
    }

    unsigned count = 0;
    for (uint8_t address = 0x08; address <= 0x77; ++address) {
        if (i2c_master_probe(s_i2c_bus, address, 25) == ESP_OK) {
            if (count < capacity) {
                addresses[count] = address;
            }
            ++count;
        }
    }
    return count;
}

static void print_i2c_json(void)
{
    uint8_t addresses[112] = {0};
    unsigned count = collect_i2c_addresses(addresses, sizeof(addresses));
    unsigned emitted = count < sizeof(addresses) ? count : sizeof(addresses);

    printf("\"i2c_ready\":%s,\"i2c_count\":%u,\"i2c_addresses\":[",
           s_i2c_ready ? "true" : "false", count);
    for (unsigned i = 0; i < emitted; ++i) {
        printf("%s\"0x%02X\"", i ? "," : "", addresses[i]);
    }
    printf("]");
}

static void send_status(void)
{
    uint32_t flash_bytes = 0;
    (void)esp_flash_get_size(NULL, &flash_bytes);
    size_t psram_bytes = esp_psram_get_size();
    size_t internal_heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t free_heap = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    esp_chip_info_t chip = {0};
    esp_chip_info(&chip);

    send_line_prefix();
    printf("{\"type\":\"status\",\"board\":\"Waveshare ESP32-S3-AUDIO-Board\","
           "\"chip\":\"ESP32-S3\",\"revision\":%d,\"cores\":%d,"
           "\"flash_bytes\":%" PRIu32 ",\"psram_bytes\":%u,"
           "\"internal_heap_free\":%u,\"heap_8bit_free\":%u,"
           "\"led_count\":%u,\"led_gpio\":38,",
           chip.revision, chip.cores, flash_bytes, (unsigned)psram_bytes,
           (unsigned)internal_heap, (unsigned)free_heap, BOARD_RGB_COUNT);
    print_i2c_json();
    printf(",\"servo_output_enabled\":false,\"audio_pa_enabled\":false}\n");
    fflush(stdout);
}

static void send_hello(void)
{
    send_line_prefix();
    printf("{\"type\":\"hello\",\"protocol\":\"fingeen-usb-v1\","
           "\"firmware\":\"0.2.0-hwlink\","
           "\"board\":\"Waveshare ESP32-S3-AUDIO-Board\","
           "\"led_count\":%u,\"led_gpio\":38,"
           "\"servo_mode\":\"preview_only\","
           "\"actuator_outputs_enabled\":false}\n", BOARD_RGB_COUNT);
    fflush(stdout);
    send_status();
}

static void send_ack(const char *command, bool ok, const char *message)
{
    send_line_prefix();
    printf("{\"type\":\"ack\",\"command\":\"%s\",\"ok\":%s,"
           "\"message\":\"%s\"}\n",
           command, ok ? "true" : "false", message);
    fflush(stdout);
}

static void scan_i2c(void)
{
    send_line_prefix();
    printf("{\"type\":\"scan\",");
    print_i2c_json();
    printf("}\n");
    fflush(stdout);
}

static void handle_command(char *line)
{
    int index = 0;
    int red = 0;
    int green = 0;
    int blue = 0;
    int angle = 0;
    int channel = 0;

    while (isspace((unsigned char)*line)) {
        ++line;
    }
    size_t length = strlen(line);
    while (length > 0 && isspace((unsigned char)line[length - 1])) {
        line[--length] = '\0';
    }
    if (length == 0) {
        return;
    }

    if (strcmp(line, "PING") == 0) {
        send_ack("PING", true, "USB command received by firmware");
        return;
    }
    if (strcmp(line, "STATUS") == 0) {
        send_status();
        return;
    }
    if (strcmp(line, "SCAN") == 0) {
        scan_i2c();
        return;
    }
    if (strcmp(line, "CLEAR") == 0) {
        set_led_all(0, 0, 0);
        send_ack("CLEAR", true, "All seven onboard RGB LEDs cleared");
        return;
    }
    if (sscanf(line, "LED %d %d %d %d", &index, &red, &green, &blue) == 4) {
        if (index < 0 || index >= BOARD_RGB_COUNT) {
            send_ack("LED", false, "LED index must be 0 to 6");
            return;
        }
        set_led_pixel((uint32_t)index, red, green, blue);
        esp_err_t err = led_strip_refresh(s_led_strip);
        send_ack("LED", err == ESP_OK,
                 err == ESP_OK ? "RGB LED command applied (brightness capped at 48/255)" :
                                 "WS2812 refresh failed");
        return;
    }
    if (sscanf(line, "LEDALL %d %d %d", &red, &green, &blue) == 3) {
        set_led_all(red, green, blue);
        send_ack("LEDALL", true, "RGB color applied to all seven LEDs");
        return;
    }
    if (sscanf(line, "SERVO_PREVIEW %d %d", &channel, &angle) == 2) {
        bool valid = channel >= 0 && channel <= 15 && angle >= 0 && angle <= 180;
        send_line_prefix();
        printf("{\"type\":\"servo_preview\",\"received\":%s,"
               "\"channel\":%d,\"angle_degrees\":%d,"
               "\"output_enabled\":false,"
               "\"reason\":\"PCA9685 servo driver and external servo power are not commissioned\"}\n",
               valid ? "true" : "false", channel, angle);
        fflush(stdout);
        return;
    }

    ESP_LOGW(TAG, "Unknown USB command: %s", line);
    send_ack("UNKNOWN", false, "Command not recognized");
}

static void usb_command_task(void *argument)
{
    (void)argument;
    char line[SERIAL_LINE_MAX];

    vTaskDelay(pdMS_TO_TICKS(500));
    send_hello();

    while (true) {
        if (fgets(line, sizeof(line), stdin) != NULL) {
            handle_command(line);
        } else {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
}

esp_err_t fingeen_hardware_link_init(void)
{
    const i2c_master_bus_config_t i2c_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = BOARD_I2C_SDA,
        .scl_io_num = BOARD_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .intr_priority = 0,
        .trans_queue_depth = 0,
        .flags.enable_internal_pullup = true,
    };

    esp_err_t err = i2c_new_master_bus(&i2c_config, &s_i2c_bus);
    if (err == ESP_OK) {
        s_i2c_ready = true;
    } else {
        ESP_LOGE(TAG, "I2C bus init failed: %s", esp_err_to_name(err));
        s_i2c_ready = false;
    }

    const led_strip_config_t led_config = {
        .strip_gpio_num = BOARD_RGB_GPIO,
        .max_leds = BOARD_RGB_COUNT,
        .led_model = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
        .flags.invert_out = false,
    };
    const led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
        .mem_block_symbols = 64,
        .flags.with_dma = false,
    };

    err = led_strip_new_rmt_device(&led_config, &rmt_config, &s_led_strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "WS2812 ring init failed on GPIO38: %s", esp_err_to_name(err));
        return err;
    }

    (void)led_strip_clear(s_led_strip);
    ESP_LOGI(TAG, "USB hardware link ready: WS2812 x7 on GPIO38, I2C=%s",
             s_i2c_ready ? "ready" : "unavailable");
    return ESP_OK;
}

void fingeen_hardware_link_start(void)
{
    BaseType_t created = xTaskCreate(usb_command_task, "fingeen_usb_link",
                                     4096, NULL, 5, NULL);
    if (created != pdPASS) {
        ESP_LOGE(TAG, "Could not create USB hardware-link task");
    }
}
