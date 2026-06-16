#pragma once

#include <stddef.h>
#include <stdint.h>
#include "transit_data.h"

#ifdef __cplusplus
extern "C" {
#endif

// Stream-decode GTFS-RT feed; collect arrival timestamps per configured direction.
bool td_gtfs_apply_feed(td_config_t *p_cfg, const uint8_t *p_data, size_t len);

#ifdef __cplusplus
}
#endif
