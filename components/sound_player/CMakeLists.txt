idf_component_register(
    SRCS "sound_player.c"
    INCLUDE_DIRS "."
    REQUIRES
        driver
        fatfs
        freertos
        bsp_extra
        chmorgan__esp-audio-player
)