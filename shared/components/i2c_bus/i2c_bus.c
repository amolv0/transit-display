#include "i2c_bus.h"

#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "i2c";

static i2c_master_bus_handle_t m_bus;

esp_err_t i2c_bus_init(void)
{
    if (m_bus != NULL)
    {
        return ESP_OK;
    }

    i2c_master_bus_config_t cfg = {
        .i2c_port = 0,
        .sda_io_num = GPIO_NUM_47,
        .scl_io_num = GPIO_NUM_48,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t ret = i2c_new_master_bus(&cfg, &m_bus);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "bus");
        return ret;
    }
    ESP_LOGI(TAG, "ok");
    return ESP_OK;
}

i2c_master_bus_handle_t i2c_bus_get(void)
{
    return m_bus;
}
