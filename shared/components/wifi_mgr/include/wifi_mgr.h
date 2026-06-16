#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Initialize WiFi stack and connect. Blocks until connected or timeout.
esp_err_t wifi_mgr_init(const char *p_ssid, const char *p_password);

// True after STA has obtained an IP address.
bool wifi_mgr_is_connected(void);

#ifdef __cplusplus
}
#endif
