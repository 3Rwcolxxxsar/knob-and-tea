idf_component_register(
    SRCS "main.c" "tea_ritual.cpp" "tea_capture.cpp"
    PRIV_REQUIRES esp_lcd esp_lcd_st7801 esp_driver_gpio esp_driver_pcnt esp_driver_spi
                  esp_driver_i2c esp_timer esp_psram esp_app_format spi_flash esp_driver_uart
)

# Hardware-only, deterministic performance replay. Disabled in normal firmware.
if(TEA_BENCHMARK)
    target_sources(${COMPONENT_LIB} PRIVATE "../tests/device_benchmark.cpp")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TEA_BENCHMARK=1)
    target_link_options(${COMPONENT_LIB} INTERFACE
        "-Wl,--wrap=esp_lcd_panel_draw_bitmap"
        "-Wl,--wrap=esp_lcd_panel_io_register_event_callbacks")
endif()
