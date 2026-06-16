#include "sd_storage.h"

#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

static const char *TAG = "sd";

static sdmmc_card_t *mp_card;
static bool m_mounted;

esp_err_t sd_storage_mount(void)
{
    if (m_mounted)
    {
        return ESP_OK;
    }

    esp_vfs_fat_sdmmc_mount_config_t mount_cfg = {
        .format_if_mount_failed = false,
        .max_files = 4,
        .allocation_unit_size = 16 * 1024,
    };

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.max_freq_khz = SDMMC_FREQ_HIGHSPEED;

    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.clk = GPIO_NUM_39;
    slot.cmd = GPIO_NUM_41;
    slot.d0 = GPIO_NUM_40;
    slot.d1 = GPIO_NUM_1;
    slot.d2 = GPIO_NUM_2;
    slot.d3 = GPIO_NUM_38;
    slot.width = 4;
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    esp_err_t ret = esp_vfs_fat_sdmmc_mount(SD_MOUNT_POINT, &host, &slot, &mount_cfg, &mp_card);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "mount");
        return ret;
    }

    m_mounted = true;
    sdmmc_card_print_info(stdout, mp_card);
    ESP_LOGI(TAG, "ok");
    return ESP_OK;
}

void sd_storage_unmount(void)
{
    if (!m_mounted)
    {
        return;
    }
    esp_vfs_fat_sdcard_unmount(SD_MOUNT_POINT, mp_card);
    m_mounted = false;
}

const char *sd_storage_mount_point(void)
{
    return SD_MOUNT_POINT;
}
