# Board glue for the M5Stack Core2: M5Unified bring-up, touch, the frame
# loop and the panel output (SPI DMA), UART0 console.
idf_component_register(
    SRCS "board.cpp" "panel_spi.cpp" "console.c"
    INCLUDE_DIRS "."
    REQUIRES shapo-gfx
    PRIV_REQUIRES m5unified m5gfx esp_timer esp_driver_uart
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra)
