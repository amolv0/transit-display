#pragma once

#include <stddef.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// HTTPS GET url; response body written to PSRAM buffer. *p_len in = capacity, out = bytes read.
esp_err_t net_http_get_to_psram(const char *p_url, char *p_buf, size_t *p_len);

#ifdef __cplusplus
}
#endif
