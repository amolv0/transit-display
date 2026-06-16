#include "td_refresh.h"

#include <string.h>

void td_refresh_init(td_refresh_state_t *p_state)
{
    if (p_state == NULL)
    {
        return;
    }
    memset(p_state, 0, sizeof(*p_state));
}

static void _snapshot_times(td_refresh_state_t *p_state, const rc_board_t *p_board)
{
    for (int g = 0; g < p_board->group_count && g < 8; g++)
    {
        const rc_group_t *p_grp = &p_board->groups[g];
        strncpy(p_state->times[g][0][0], p_grp->dir_a.next ? p_grp->dir_a.next : "", 8);
        strncpy(p_state->times[g][0][1],
                p_grp->dir_a.following ? p_grp->dir_a.following : "",
                8);
        strncpy(p_state->times[g][1][0], p_grp->dir_b.next ? p_grp->dir_b.next : "", 8);
        strncpy(p_state->times[g][1][1],
                p_grp->dir_b.following ? p_grp->dir_b.following : "",
                8);
    }
    strncpy(p_state->now_stamp, p_board->now_stamp ? p_board->now_stamp : "", sizeof(p_state->now_stamp) - 1);
}

static bool _shown_changed(const td_refresh_state_t *p_state, const rc_board_t *p_board)
{
    if (!p_state->has_snapshot)
    {
        return true;
    }
    for (int g = 0; g < p_board->group_count && g < 8; g++)
    {
        const rc_group_t *p_grp = &p_board->groups[g];
        if (strcmp(p_state->times[g][0][0], p_grp->dir_a.next ? p_grp->dir_a.next : "") != 0)
        {
            return true;
        }
        if (strcmp(p_state->times[g][0][1],
                   p_grp->dir_a.following ? p_grp->dir_a.following : "") != 0)
        {
            return true;
        }
        if (strcmp(p_state->times[g][1][0], p_grp->dir_b.next ? p_grp->dir_b.next : "") != 0)
        {
            return true;
        }
        if (strcmp(p_state->times[g][1][1],
                   p_grp->dir_b.following ? p_grp->dir_b.following : "") != 0)
        {
            return true;
        }
    }
    if (strstr(p_board->now_stamp ? p_board->now_stamp : "", "RECONNECTING") != NULL &&
        strstr(p_state->now_stamp, "RECONNECTING") == NULL)
    {
        return true;
    }
    return false;
}

bool td_refresh_should_repaint(td_refresh_state_t *p_state, const rc_board_t *p_board,
                               int64_t now_ms)
{
    if (p_state == NULL || p_board == NULL)
    {
        return false;
    }
    if (!p_state->has_snapshot)
    {
        return true; // first paint
    }
    int64_t since = now_ms - p_state->last_repaint_ms;
    // Force a refresh if the board has gone stale, so UPDATED keeps ticking.
    if (since >= TD_MAX_REPAINT_MS)
    {
        return true;
    }
    if (!_shown_changed(p_state, p_board))
    {
        return false;
    }
    if (since < TD_MIN_REPAINT_MS)
    {
        return false;
    }
    return true;
}

void td_refresh_mark_repainted(td_refresh_state_t *p_state, const rc_board_t *p_board,
                               int64_t now_ms)
{
    if (p_state == NULL || p_board == NULL)
    {
        return;
    }
    _snapshot_times(p_state, p_board);
    p_state->last_repaint_ms = now_ms;
    p_state->has_snapshot = true;
}
