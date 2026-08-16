idf_component_register(
    SRCS "brightness_controller.c"
    INCLUDE_DIRS "."
    REQUIRES
        car_data
        driver
        esp_adc
        bsp_extra
        espressif__esp32_p4_function_ev_board
        freertos
)