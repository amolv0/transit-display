#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "render_core.h"

#ifdef __cplusplus
extern "C" {
#endif

// Floor between change-driven repaints (panel longevity).
#define TD_MIN_REPAINT_MS (3 * 60 * 1000)
// Repaint at least this often even if nothing changed, so UPDATED stays fresh.
#define TD_MAX_REPAINT_MS (5 * 60 * 1000)

typedef struct
{
    char     times[8][2][2][8]; // group, dir, slot
    char     now_stamp[48];
    int64_t  last_repaint_ms;
    bool     has_snapshot;
} td_refresh_state_t;

void td_refresh_init(td_refresh_state_t *p_state);

// Returns true when a panel refresh should run.
bool td_refresh_should_repaint(td_refresh_state_t *p_state, const rc_board_t *p_board,
                               int64_t now_ms);

void td_refresh_mark_repainted(td_refresh_state_t *p_state, const rc_board_t *p_board,
                               int64_t now_ms);

#ifdef __cplusplus
}
#endif
