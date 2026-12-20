idf_component_register(
    SRCS
        "app_main.c"
        "machine_state.c"
        "board_diag.c"
    INCLUDE_DIRS "."
    REQUIRES
        driver
        freertos
        heap
        log
        esp_system
        esp_psram
        spi_flash
)
