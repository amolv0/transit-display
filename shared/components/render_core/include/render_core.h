#pragma once

#include <stdint.h>
#include "epd_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

// One direction within a route group: its label and up to two clock times.
typedef struct
{
    const char *label;     // "OUTBOUND \xC2\xB7 OCEAN BEACH" (rendered uppercase)
    const char *next;      // next catchable departure clock time, e.g. "10:46"; "\xE2\x80\x94" if none
    const char *following; // the departure after, e.g. "10:58"; NULL/empty to omit
} rc_dir_t;

// One route group: identity (badge + name) plus its two directions.
typedef struct
{
    const char *route; // badge text, e.g. "N", "15"
    const char *name;  // destination label without route id, e.g. "Judah"
    epd_color_t color; // badge fill
    rc_dir_t    dir_a;
    rc_dir_t    dir_b;
} rc_group_t;

// The full comprehensive board (all route groups, static -- no pagination).
typedef struct
{
    const char       *address;   // header left, e.g. "250 KING ST"
    const char       *now_stamp; // header right, e.g. "NOW 10:42" (+ " \xC2\xB7 RECONNECTING")
    const rc_group_t *groups;
    int               group_count;
} rc_board_t;

// Render the board into the e-paper framebuffer (does not refresh the panel).
void rc_render_board(const rc_board_t *p_board);

#ifdef __cplusplus
}
#endif
