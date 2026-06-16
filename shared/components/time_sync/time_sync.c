#include "time_sync.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_sntp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"

static const char *TAG = "time";

#define k_pcf_addr 0x51

static bool m_time_set;

static uint8_t _to_bcd(int v)
{
    return (uint8_t)(((v / 10) << 4) | (v % 10));
}

static esp_err_t _rtc_write(const struct tm *p_tm)
{
    i2c_master_bus_handle_t bus = i2c_bus_get();
    if (bus == NULL || p_tm == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = k_pcf_addr,
        .scl_speed_hz = 100000,
    };
    i2c_master_dev_handle_t dev;
    esp_err_t ret = i2c_master_bus_add_device(bus, &dev_cfg, &dev);
    if (ret != ESP_OK)
    {
        return ret;
    }

    uint8_t data[8] = {
        0x04,
        _to_bcd(p_tm->tm_sec),
        _to_bcd(p_tm->tm_min),
        _to_bcd(p_tm->tm_hour),
        _to_bcd(p_tm->tm_mday),
        (uint8_t)(p_tm->tm_wday & 0x07),
        _to_bcd(p_tm->tm_mon + 1),
        _to_bcd(p_tm->tm_year % 100),
    };
    ret = i2c_master_transmit(dev, data, sizeof(data), 200);
    i2c_master_bus_rm_device(dev);
    if (ret == ESP_OK)
    {
        ESP_LOGI(TAG, "rtc seeded");
    }
    return ret;
}

static void _sntp_cb(struct timeval *tv)
{
    (void)tv;
    m_time_set = true;
    struct tm local_tm;
    time_t now = time(NULL);
    localtime_r(&now, &local_tm);
    _rtc_write(&local_tm);
    ESP_LOGI(TAG, "sntp ok");
}

esp_err_t time_sync_init(const char *p_tz)
{
    if (p_tz != NULL)
    {
        setenv("TZ", p_tz, 1);
        tzset();
    }

    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_setservername(1, "time.google.com");
    esp_sntp_set_time_sync_notification_cb(_sntp_cb);
    esp_sntp_init();
    return ESP_OK;
}

esp_err_t time_sync_wait(int timeout_ms)
{
    const int step_ms = 200;
    int waited = 0;
    while (!m_time_set && waited < timeout_ms)
    {
        vTaskDelay(pdMS_TO_TICKS(step_ms));
        waited += step_ms;
    }
    if (!m_time_set)
    {
        ESP_LOGW(TAG, "timeout");
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}

bool time_sync_is_set(void)
{
    return m_time_set;
}

time_t time_sync_now(void)
{
    return time(NULL);
}

void time_sync_format_clock(time_t ts, char *p_buf, size_t buf_len)
{
    if (p_buf == NULL || buf_len == 0)
    {
        return;
    }
    struct tm local_tm;
    localtime_r(&ts, &local_tm);

    // 12-hour clock without AM/PM (iPhone-style): 0->12, 13->1, etc.
    int hour12 = local_tm.tm_hour % 12;
    if (hour12 == 0)
    {
        hour12 = 12;
    }
    snprintf(p_buf, buf_len, "%d:%02d", hour12, local_tm.tm_min);
}

void time_sync_format_now_stamp(char *p_buf, size_t buf_len, bool reconnecting)
{
    if (p_buf == NULL || buf_len == 0)
    {
        return;
    }
    char clk[16];
    time_sync_format_clock(time_sync_now(), clk, sizeof(clk));
    if (reconnecting)
    {
        snprintf(p_buf, buf_len, "UPDATED %s \xC2\xB7 RECONNECTING", clk);
    }
    else
    {
        snprintf(p_buf, buf_len, "UPDATED %s", clk);
    }
}
