idf_component_register(
    SRCS "net_http.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_http_client mbedtls
)
