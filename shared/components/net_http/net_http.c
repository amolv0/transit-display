#include "net_http.h"

#include <string.h>
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"

static const char *TAG = "http";

typedef struct
{
    char *p_buf;
    size_t cap;
    size_t len;
} http_buf_t;

static esp_err_t _evt(esp_http_client_event_t *p_evt)
{
    http_buf_t *p_ctx = (http_buf_t *)p_evt->user_data;
    if (p_evt->event_id == HTTP_EVENT_ON_DATA && p_evt->data_len > 0 && p_ctx != NULL)
    {
        if (p_ctx->len + p_evt->data_len > p_ctx->cap)
        {
            ESP_LOGE(TAG, "overflow");
            return ESP_FAIL;
        }
        memcpy(p_ctx->p_buf + p_ctx->len, p_evt->data, p_evt->data_len);
        p_ctx->len += p_evt->data_len;
    }
    return ESP_OK;
}

esp_err_t net_http_get_to_psram(const char *p_url, char *p_buf, size_t *p_len)
{
    if (p_url == NULL || p_buf == NULL || p_len == NULL || *p_len == 0)
    {
        return ESP_ERR_INVALID_ARG;
    }

    http_buf_t ctx = {
        .p_buf = p_buf,
        .cap = *p_len,
        .len = 0,
    };

    esp_http_client_config_t cfg = {
        .url = p_url,
        .event_handler = _evt,
        .user_data = &ctx,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 60000,
        .buffer_size = 4096,
    };

    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (client == NULL)
    {
        return ESP_FAIL;
    }

    esp_err_t ret = esp_http_client_perform(client);
    if (ret == ESP_OK)
    {
        int status = esp_http_client_get_status_code(client);
        if (status != 200)
        {
            ESP_LOGE(TAG, "status %d", status);
            ret = ESP_FAIL;
        }
        else
        {
            *p_len = ctx.len;
            ESP_LOGI(TAG, "%u bytes", (unsigned)ctx.len);
        }
    }
    else
    {
        ESP_LOGE(TAG, "perform");
    }

    esp_http_client_cleanup(client);
    return ret;
}
