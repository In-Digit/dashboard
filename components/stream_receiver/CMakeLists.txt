idf_component_register(
    SRCS "stream_receiver.c"
    INCLUDE_DIRS "."
    REQUIRES
        lwip
        esp_netif
        freertos
        car_data
        esp_timer
        view_model
        esp_wifi
        event_sound
)