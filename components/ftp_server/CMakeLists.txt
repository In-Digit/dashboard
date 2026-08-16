idf_component_register(
    SRCS "ftp_server.c"
    INCLUDE_DIRS "."
    REQUIRES freertos lwip fatfs
)