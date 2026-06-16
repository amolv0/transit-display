idf_component_register(
    SRCS "epd_driver.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES driver esp_driver_i2c esp_timer i2c_bus
)
