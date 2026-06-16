#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "render_core.h"
#include "transit_data.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TD_TIME_SLOTS 2

typedef struct
{
    rc_group_t groups[TD_MAX_GROUPS];
    rc_dir_t   dirs[TD_MAX_GROUPS][TD_MAX_DIRS];
    char       labels[TD_MAX_GROUPS][TD_MAX_DIRS][TD_LABEL_MAX];
    char       times[TD_MAX_GROUPS][TD_MAX_DIRS][TD_TIME_SLOTS][8];
    char       address[64];
    char       now_stamp[48];
    int        group_count;
} td_board_storage_t;

// Build rc_board_t from config + collected arrivals (catchable filter applied).
void td_board_build(const td_config_t *p_cfg, td_board_storage_t *p_store, rc_board_t *p_out,
                    bool reconnecting);

#ifdef __cplusplus
}
#endif
