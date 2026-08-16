idf_component_register(
    SRCS main.c
    INCLUDE_DIRS .
    REQUIRES
        nvs_flash
        esp_timer
        car_data
        config_manager
        rtc_driver
        view_model
        brightness_controller
        stream_receiver
        gui
        lvgl__lvgl
        espressif__esp32_p4_function_ev_board
        bsp_extra
        esp_wifi
        esp_netif
        esp_event
        wifi_manager
        ntp_sync
        ftp_server
        event_sound
)