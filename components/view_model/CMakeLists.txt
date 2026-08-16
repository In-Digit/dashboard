idf_component_register(
    SRCS "dashboard_view_model.c" "clock_view_model.c"
    INCLUDE_DIRS "."
    REQUIRES lvgl__lvgl car_data stream_receiver rtc_driver gui drive_mode_detector sound_player trip_manager 
)