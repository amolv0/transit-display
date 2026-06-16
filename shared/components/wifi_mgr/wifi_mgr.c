#include "wifi_mgr.h"

#include <string.h>
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "nvs_flash.h"

static const char *TAG = "wifi";

#define k_wifi_connected_bit BIT0
#define k_wifi_fail_bit      BIT1
#define k_wifi_max_retry     15
#define k_wifi_timeout_ms    30000

static EventGroupHandle_t m_events;
static int m_retries;
static bool m_got_ip;

static void _event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START)
    {
        esp_wifi_connect();
    }
    else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
    {
        m_got_ip = false;
        if (m_events == NULL)
        {
            return;
        }
        if ((xEventGroupGetBits(m_events) & k_wifi_connected_bit) == 0 &&
            m_retries < k_wifi_max_retry)
        {
            esp_wifi_connect();
            m_retries++;
            ESP_LOGW(TAG, "retry %d", m_retries);
        }
        else if ((xEventGroupGetBits(m_events) & k_wifi_connected_bit) == 0)
        {
            xEventGroupSetBits(m_events, k_wifi_fail_bit);
        }
        else
        {
            ESP_LOGW(TAG, "reconnect");
            esp_wifi_connect();
        }
    }
    else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
    {
        ip_event_got_ip_t *p_event = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "ip " IPSTR, IP2STR(&p_event->ip_info.ip));
        m_retries = 0;
        m_got_ip = true;
        xEventGroupSetBits(m_events, k_wifi_connected_bit);
    }
}

esp_err_t wifi_mgr_init(const char *p_ssid, const char *p_password)
{
    if (p_ssid == NULL || p_password == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_RETURN_ON_ERROR(ret, TAG, "nvs");

    m_events = xEventGroupCreate();
    m_retries = 0;
    m_got_ip = false;

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t inst_wifi;
    esp_event_handler_instance_t inst_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &_event_handler, NULL, &inst_wifi));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &_event_handler, NULL, &inst_ip));

    wifi_config_t wcfg = {0};
    strncpy((char *)wcfg.sta.ssid, p_ssid, sizeof(wcfg.sta.ssid) - 1);
    strncpy((char *)wcfg.sta.password, p_password, sizeof(wcfg.sta.password) - 1);
    wcfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wcfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "connecting %s", p_ssid);

    EventBits_t bits = xEventGroupWaitBits(
        m_events,
        k_wifi_connected_bit | k_wifi_fail_bit,
        pdFALSE,
        pdFALSE,
        pdMS_TO_TICKS(k_wifi_timeout_ms));

    if (bits & k_wifi_connected_bit)
    {
        return ESP_OK;
    }
    ESP_LOGE(TAG, "connect fail");
    return ESP_FAIL;
}

bool wifi_mgr_is_connected(void)
{
    return m_got_ip;
}
