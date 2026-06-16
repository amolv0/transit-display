#include "td_board.h"

#include <stdlib.h>
#include <string.h>
#include "time_sync.h"

static const char k_dash[] = "\xE2\x80\x94";

static int _cmp_time(const void *a, const void *b)
{
    time_t ta = *(const time_t *)a;
    time_t tb = *(const time_t *)b;
    if (ta < tb)
    {
        return -1;
    }
    if (ta > tb)
    {
        return 1;
    }
    return 0;
}

static void _pick_catchable(const td_dir_t *p_dir, time_t now, char out[TD_TIME_SLOTS][8])
{
    time_t catchable[TD_MAX_ARRIVALS];
    int n = 0;
    time_t floor_ts = now + (time_t)p_dir->walk_min * 60;

    for (int i = 0; i < p_dir->arrival_count && n < TD_MAX_ARRIVALS; i++)
    {
        if (p_dir->arrivals[i] >= floor_ts)
        {
            catchable[n++] = p_dir->arrivals[i];
        }
    }
    qsort(catchable, (size_t)n, sizeof(time_t), _cmp_time);

    if (n > 0)
    {
        time_sync_format_clock(catchable[0], out[0], 8);
    }
    else
    {
        strncpy(out[0], k_dash, 8);
    }

    if (n > 1)
    {
        time_sync_format_clock(catchable[1], out[1], 8);
        out[1][7] = '\0';
    }
    else
    {
        out[1][0] = '\0';
    }
}

void td_board_build(const td_config_t *p_cfg, td_board_storage_t *p_store, rc_board_t *p_out,
                    bool reconnecting)
{
    if (p_cfg == NULL || p_store == NULL || p_out == NULL)
    {
        return;
    }

    time_t now = time_sync_now();
    strncpy(p_store->address, p_cfg->address, sizeof(p_store->address) - 1);
    time_sync_format_now_stamp(p_store->now_stamp, sizeof(p_store->now_stamp), reconnecting);
    p_store->group_count = p_cfg->group_count;

    for (int g = 0; g < p_cfg->group_count; g++)
    {
        const td_group_t *p_src = &p_cfg->groups[g];
        rc_group_t *p_grp = &p_store->groups[g];

        p_grp->route = p_src->route;
        p_grp->name = p_src->name;
        p_grp->color = p_src->color;

        for (int d = 0; d < p_src->dir_count; d++)
        {
            const td_dir_t *p_sdir = &p_src->dirs[d];
            rc_dir_t *p_ddir = &p_store->dirs[g][d];

            strncpy(p_store->labels[g][d], p_sdir->label, TD_LABEL_MAX - 1);
            p_ddir->label = p_store->labels[g][d];

            _pick_catchable(p_sdir, now, p_store->times[g][d]);
            p_ddir->next = p_store->times[g][d][0];
            p_ddir->following = p_store->times[g][d][1][0] ? p_store->times[g][d][1] : NULL;

            if (d == 0)
            {
                p_grp->dir_a = *p_ddir;
            }
            else
            {
                p_grp->dir_b = *p_ddir;
            }
        }
    }

    p_out->address = p_store->address;
    p_out->now_stamp = p_store->now_stamp;
    p_out->groups = p_store->groups;
    p_out->group_count = p_store->group_count;
}
