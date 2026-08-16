idf_component_register(
    SRCS "trip_manager.c"
    INCLUDE_DIRS "."
    REQUIRES car_data esp_timer drive_mode_detector
)