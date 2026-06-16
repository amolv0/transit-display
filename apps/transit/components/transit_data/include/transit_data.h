#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "epd_driver.h"
#include "render_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TD_MAX_GROUPS      8
#define TD_MAX_DIRS        2
#define TD_MAX_ARRIVALS    16
#define TD_LABEL_MAX       72
#define TD_ROUTE_MAX       8
#define TD_NAME_MAX        48
#define TD_STOP_ID_MAX     12

typedef struct
{
    char     label[TD_LABEL_MAX];
    char     stop_id[TD_STOP_ID_MAX];
    int      direction_id;
    int      walk_min;
    time_t   arrivals[TD_MAX_ARRIVALS];
    int      arrival_count;
} td_dir_t;

typedef struct
{
    char         route[TD_ROUTE_MAX];
    char         name[TD_NAME_MAX];
    epd_color_t  color;
    td_dir_t     dirs[TD_MAX_DIRS];
    int          dir_count;
} td_group_t;

typedef struct
{
    char     address[64];
    char     api_key[64];
    char     timezone[64];
    int      poll_seconds;
    td_group_t groups[TD_MAX_GROUPS];
    int      group_count;
} td_config_t;

// Load /sdcard/config.json into p_cfg.
bool td_config_load(td_config_t *p_cfg, const char *p_path);

// Build 511 TripUpdates URL into buf.
void td_config_tripupdates_url(const td_config_t *p_cfg, char *p_buf, size_t buf_len);

#ifdef __cplusplus
}
#endif
