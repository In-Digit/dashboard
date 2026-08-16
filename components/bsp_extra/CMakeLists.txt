idf_component_register(
    SRCS "src/bsp_board_extra.c"
    INCLUDE_DIRS "include"
    REQUIRES driver espressif__esp_codec_dev chmorgan__esp-audio-player
    PRIV_REQUIRES esp_timer fatfs esp_psram esp_mm 
)