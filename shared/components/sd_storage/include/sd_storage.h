#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SD_MOUNT_POINT "/sdcard"

esp_err_t sd_storage_mount(void);
void sd_storage_unmount(void);
const char *sd_storage_mount_point(void);

#ifdef __cplusplus
}
#endif
