#include "td_gtfs.h"

#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gtfs-realtime.pb.h"
#include "pb_decode.h"
#include "time_sync.h"

static const char *TAG = "gtfs";

#define k_max_matches (TD_MAX_GROUPS * TD_MAX_DIRS)

typedef struct
{
    const char *route_id;
    td_dir_t   *p_dir;
} match_entry_t;

typedef struct
{
    match_entry_t entries[k_max_matches];
    int           count;
} match_table_t;

static match_table_t m_matches;

static void _clear_arrivals(td_config_t *p_cfg)
{
    for (int g = 0; g < p_cfg->group_count; g++)
    {
        td_group_t *p_grp = &p_cfg->groups[g];
        for (int d = 0; d < p_grp->dir_count; d++)
        {
            p_grp->dirs[d].arrival_count = 0;
        }
    }
}

static void _build_matches(td_config_t *p_cfg)
{
    m_matches.count = 0;
    for (int g = 0; g < p_cfg->group_count; g++)
    {
        td_group_t *p_grp = &p_cfg->groups[g];
        for (int d = 0; d < p_grp->dir_count; d++)
        {
            if (m_matches.count >= k_max_matches)
            {
                return;
            }
            match_entry_t *p_e = &m_matches.entries[m_matches.count++];
            p_e->route_id = p_grp->route;
            p_e->p_dir = &p_grp->dirs[d];
        }
    }
}

static td_dir_t *_find_dir(const char *p_route, int direction_id, const char *p_stop)
{
    for (int i = 0; i < m_matches.count; i++)
    {
        match_entry_t *p_e = &m_matches.entries[i];
        if (strcmp(p_e->route_id, p_route) != 0)
        {
            continue;
        }
        if (p_e->p_dir->direction_id != direction_id)
        {
            continue;
        }
        if (strcmp(p_e->p_dir->stop_id, p_stop) != 0)
        {
            continue;
        }
        return p_e->p_dir;
    }
    return NULL;
}

static void _add_arrival(td_dir_t *p_dir, time_t ts)
{
    if (p_dir == NULL || ts <= 0 || p_dir->arrival_count >= TD_MAX_ARRIVALS)
    {
        return;
    }
    p_dir->arrivals[p_dir->arrival_count++] = ts;
}

static void _process_trip_update(const transit_realtime_TripUpdate *p_tu)
{
    if (p_tu == NULL)
    {
        return;
    }

    const transit_realtime_TripDescriptor *p_trip = &p_tu->trip;
    if (p_trip->route_id[0] == '\0')
    {
        return;
    }

    int direction_id = p_trip->has_direction_id ? p_trip->direction_id : 0;

    for (pb_size_t i = 0; i < p_tu->stop_time_update_count; i++)
    {
        const transit_realtime_TripUpdate_StopTimeUpdate *p_stu = &p_tu->stop_time_update[i];
        if (p_stu->stop_id[0] == '\0')
        {
            continue;
        }

        td_dir_t *p_dir = _find_dir(p_trip->route_id, direction_id, p_stu->stop_id);
        if (p_dir == NULL)
        {
            continue;
        }

        time_t ts = 0;
        if (p_stu->has_arrival && p_stu->arrival.has_time)
        {
            ts = (time_t)p_stu->arrival.time;
        }
        else if (p_stu->has_departure && p_stu->departure.has_time)
        {
            ts = (time_t)p_stu->departure.time;
        }
        _add_arrival(p_dir, ts);
    }
}

static void _process_entity(const transit_realtime_FeedEntity *p_entity)
{
    if (p_entity == NULL || p_entity->is_deleted || !p_entity->has_trip_update)
    {
        return;
    }
    _process_trip_update(&p_entity->trip_update);
}

// FeedEntity is large (inline TripUpdate with stop_time_update[256], Alert, etc.),
// so it lives in PSRAM and is reused across the sequential decode callbacks.
static transit_realtime_FeedEntity *mp_entity;

static int m_entity_idx;

static bool _entity_cb(pb_istream_t *stream, const pb_field_t *field, void **arg)
{
    (void)field;
    (void)arg;
    if (mp_entity == NULL)
    {
        return false;
    }
    memset(mp_entity, 0, sizeof(*mp_entity));
    if (!pb_decode(stream, transit_realtime_FeedEntity_fields, mp_entity))
    {
        ESP_LOGE(TAG, "entity decode: %s", PB_GET_ERROR(stream));
        return false;
    }
    _process_entity(mp_entity);

    // The feed has ~1300 entities; yield periodically so the idle task runs
    // and the task watchdog stays happy during the multi-second decode.
    if ((++m_entity_idx & 0x7F) == 0)
    {
        vTaskDelay(1);
    }
    return true;
}

bool td_gtfs_apply_feed(td_config_t *p_cfg, const uint8_t *p_data, size_t len)
{
    if (p_cfg == NULL || p_data == NULL || len == 0)
    {
        return false;
    }

    _clear_arrivals(p_cfg);
    _build_matches(p_cfg);
    m_entity_idx = 0;

    mp_entity = heap_caps_malloc(sizeof(*mp_entity), MALLOC_CAP_SPIRAM);
    if (mp_entity == NULL)
    {
        ESP_LOGE(TAG, "entity psram");
        return false;
    }

    transit_realtime_FeedMessage msg = transit_realtime_FeedMessage_init_zero;
    msg.entity.funcs.decode = _entity_cb;

    pb_istream_t stream = pb_istream_from_buffer(p_data, len);
    bool ok = pb_decode(&stream, transit_realtime_FeedMessage_fields, &msg);

    heap_caps_free(mp_entity);
    mp_entity = NULL;

    if (!ok)
    {
        ESP_LOGE(TAG, "feed decode");
        return false;
    }

    if (msg.header.has_timestamp)
    {
        ESP_LOGI(TAG, "feed ts %ld", (long)msg.header.timestamp);
    }
    return true;
}
