idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES epd_driver render_core wifi_mgr time_sync sd_storage net_http transit_data esp_timer esp_driver_gpio
)
