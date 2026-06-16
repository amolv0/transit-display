#include "epd_driver.h"
#include "net_http.h"
#include "render_core.h"
#include "sd_storage.h"
#include "secrets.h"
#include "td_board.h"
#include "td_gtfs.h"
#include "td_refresh.h"
#include "time_sync.h"
#include "transit_data.h"
#include "wifi_mgr.h"

#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "main";

// Peak SFMTA feed is ~1MB; give generous headroom (PSRAM is 8MB).
#define k_http_buf_size (2 * 1024 * 1024)

// PhotoPainter KEY button (active-low) -- manual "refresh now".
#define k_btn_gpio GPIO_NUM_4

static SemaphoreHandle_t m_btn_sem;

static void IRAM_ATTR _btn_isr(void *arg)
{
    (void)arg;
    BaseType_t hpw = pdFALSE;
    xSemaphoreGiveFromISR(m_btn_sem, &hpw);
    if (hpw)
    {
        portYIELD_FROM_ISR();
    }
}

static void _button_init(void)
{
    m_btn_sem = xSemaphoreCreateBinary();

    gpio_config_t io = {
        .pin_bit_mask = 1ULL << k_btn_gpio,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    gpio_config(&io);

    // ISR service may already be installed by another driver; ignore that.
    gpio_install_isr_service(0);
    gpio_isr_handler_add(k_btn_gpio, _btn_isr, NULL);
    ESP_LOGI(TAG, "btn gpio%d", k_btn_gpio);
}

static esp_err_t _fetch_and_apply(td_config_t *p_cfg, bool *p_ok)
{
    char url[256];
    td_config_tripupdates_url(p_cfg, url, sizeof(url));

    char *p_buf = (char *)heap_caps_malloc(k_http_buf_size, MALLOC_CAP_SPIRAM);
    if (p_buf == NULL)
    {
        ESP_LOGE(TAG, "psram");
        *p_ok = false;
        return ESP_ERR_NO_MEM;
    }

    size_t len = k_http_buf_size;
    esp_err_t ret = net_http_get_to_psram(url, p_buf, &len);
    if (ret == ESP_OK)
    {
        *p_ok = td_gtfs_apply_feed(p_cfg, (const uint8_t *)p_buf, len);
        if (!*p_ok)
        {
            ret = ESP_FAIL;
        }
    }
    else
    {
        *p_ok = false;
    }

    heap_caps_free(p_buf);
    return ret;
}

static void _maybe_repaint(td_refresh_state_t *p_refresh, td_board_storage_t *p_store,
                          const td_config_t *p_cfg, bool stale, bool force)
{
    rc_board_t board;
    td_board_build(p_cfg, p_store, &board, stale);

    int64_t now_ms = esp_timer_get_time() / 1000;
    if (!force && !td_refresh_should_repaint(p_refresh, &board, now_ms))
    {
        return;
    }

    ESP_LOGI(TAG, "repaint");
    rc_render_board(&board);
    if (epd_refresh() == ESP_OK)
    {
        td_refresh_mark_repainted(p_refresh, &board, now_ms);
        ESP_LOGI(TAG, "shown");
    }
    else
    {
        ESP_LOGE(TAG, "refresh");
    }
}

// These are large (~several KB each); keep them off the main task stack.
static td_config_t m_cfg;
static td_board_storage_t m_store;
static td_refresh_state_t m_refresh;

void app_main(void)
{
    ESP_LOGI(TAG, "boot");

    if (epd_init() != ESP_OK)
    {
        ESP_LOGE(TAG, "epd");
        return;
    }

    if (sd_storage_mount() != ESP_OK)
    {
        ESP_LOGE(TAG, "sd");
        return;
    }

    char cfg_path[80];
    snprintf(cfg_path, sizeof(cfg_path), "%s/config.json", sd_storage_mount_point());

    if (!td_config_load(&m_cfg, cfg_path))
    {
        ESP_LOGE(TAG, "config");
        return;
    }

    if (wifi_mgr_init(CONFIG_WIFI_SSID, CONFIG_WIFI_PASSWORD) != ESP_OK)
    {
        ESP_LOGE(TAG, "wifi");
        return;
    }

    time_sync_init(m_cfg.timezone);
    if (time_sync_wait(30000) != ESP_OK)
    {
        ESP_LOGW(TAG, "ntp");
    }

    _button_init();
    td_refresh_init(&m_refresh);

    bool feed_ok = false;
    _fetch_and_apply(&m_cfg, &feed_ok);
    _maybe_repaint(&m_refresh, &m_store, &m_cfg, !feed_ok, false);

    const int poll_ms = m_cfg.poll_seconds > 0 ? m_cfg.poll_seconds * 1000 : 90000;

    while (1)
    {
        // Wake on the poll interval, or early when the KEY button is pressed.
        bool forced = (xSemaphoreTake(m_btn_sem, pdMS_TO_TICKS(poll_ms)) == pdTRUE);
        if (forced)
        {
            ESP_LOGI(TAG, "btn refresh");
        }

        feed_ok = false;
        if (_fetch_and_apply(&m_cfg, &feed_ok) != ESP_OK)
        {
            ESP_LOGW(TAG, "fetch");
        }
        _maybe_repaint(&m_refresh, &m_store, &m_cfg, !feed_ok, forced);

        // Drop any extra presses (debounce / presses during the long refresh).
        if (forced)
        {
            xSemaphoreTake(m_btn_sem, 0);
        }
    }
}
