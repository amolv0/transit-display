#pragma once

#include <stdbool.h>
#include <time.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// SNTP sync, apply TZ string, seed PCF85063 RTC.
esp_err_t time_sync_init(const char *p_tz);

// Block until SNTP has set system time (or timeout).
esp_err_t time_sync_wait(int timeout_ms);

bool time_sync_is_set(void);
time_t time_sync_now(void);

// Format local clock time into buf as "H:MM" (no leading zero on hour).
void time_sync_format_clock(time_t ts, char *p_buf, size_t buf_len);

// Format NOW stamp: "NOW H:MM" optionally with reconnect suffix.
void time_sync_format_now_stamp(char *p_buf, size_t buf_len, bool reconnecting);

#ifdef __cplusplus
}
#endif
