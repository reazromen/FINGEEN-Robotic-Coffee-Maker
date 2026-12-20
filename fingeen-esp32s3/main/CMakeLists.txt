idf_component_register(
    SRCS
        "app_main.c"
        "machine_state.c"
        "board_diag.c"
    INCLUDE_DIRS "."
    REQUIRES
        driver
        esp_psram
        spi_flash
)
