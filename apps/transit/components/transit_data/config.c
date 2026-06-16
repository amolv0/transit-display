#include "transit_data.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "cJSON.h"
#include "esp_log.h"

static const char *TAG = "cfg";

static epd_color_t _parse_color(const char *p_name)
{
    if (p_name == NULL)
    {
        return EPD_BLUE;
    }
    if (strcasecmp(p_name, "RED") == 0)
    {
        return EPD_RED;
    }
    if (strcasecmp(p_name, "GREEN") == 0)
    {
        return EPD_GREEN;
    }
    if (strcasecmp(p_name, "YELLOW") == 0)
    {
        return EPD_YELLOW;
    }
    return EPD_BLUE;
}

static bool _parse_dirs(cJSON *p_dirs, td_group_t *p_grp)
{
    int n = cJSON_GetArraySize(p_dirs);
    if (n > TD_MAX_DIRS)
    {
        n = TD_MAX_DIRS;
    }
    p_grp->dir_count = 0;
    for (int i = 0; i < n; i++)
    {
        cJSON *p_item = cJSON_GetArrayItem(p_dirs, i);
        if (!cJSON_IsObject(p_item))
        {
            continue;
        }
        td_dir_t *p_dir = &p_grp->dirs[p_grp->dir_count];
        cJSON *p_label = cJSON_GetObjectItem(p_item, "label");
        cJSON *p_stop = cJSON_GetObjectItem(p_item, "stop_id");
        cJSON *p_did = cJSON_GetObjectItem(p_item, "direction_id");
        cJSON *p_walk = cJSON_GetObjectItem(p_item, "walk_min");
        if (!cJSON_IsString(p_label) || !cJSON_IsString(p_stop))
        {
            continue;
        }
        strncpy(p_dir->label, p_label->valuestring, sizeof(p_dir->label) - 1);
        strncpy(p_dir->stop_id, p_stop->valuestring, sizeof(p_dir->stop_id) - 1);
        p_dir->direction_id = cJSON_IsNumber(p_did) ? p_did->valueint : 0;
        p_dir->walk_min = cJSON_IsNumber(p_walk) ? p_walk->valueint : 1;
        p_dir->arrival_count = 0;
        p_grp->dir_count++;
    }
    return p_grp->dir_count > 0;
}

static bool _parse_groups(cJSON *p_groups, td_config_t *p_cfg)
{
    int n = cJSON_GetArraySize(p_groups);
    if (n > TD_MAX_GROUPS)
    {
        n = TD_MAX_GROUPS;
    }
    p_cfg->group_count = 0;
    for (int i = 0; i < n; i++)
    {
        cJSON *p_item = cJSON_GetArrayItem(p_groups, i);
        if (!cJSON_IsObject(p_item))
        {
            continue;
        }
        cJSON *p_route = cJSON_GetObjectItem(p_item, "route");
        cJSON *p_name = cJSON_GetObjectItem(p_item, "name");
        cJSON *p_color = cJSON_GetObjectItem(p_item, "color");
        cJSON *p_dirs = cJSON_GetObjectItem(p_item, "dirs");
        if (!cJSON_IsString(p_route) || !cJSON_IsString(p_name) || !cJSON_IsArray(p_dirs))
        {
            continue;
        }
        td_group_t *p_grp = &p_cfg->groups[p_cfg->group_count];
        strncpy(p_grp->route, p_route->valuestring, sizeof(p_grp->route) - 1);
        strncpy(p_grp->name, p_name->valuestring, sizeof(p_grp->name) - 1);
        p_grp->color = _parse_color(cJSON_IsString(p_color) ? p_color->valuestring : NULL);
        if (!_parse_dirs(p_dirs, p_grp))
        {
            continue;
        }
        p_cfg->group_count++;
    }
    return p_cfg->group_count > 0;
}

bool td_config_load(td_config_t *p_cfg, const char *p_path)
{
    if (p_cfg == NULL || p_path == NULL)
    {
        return false;
    }
    memset(p_cfg, 0, sizeof(*p_cfg));
    p_cfg->poll_seconds = 90;
    strncpy(p_cfg->timezone, "PST8PDT,M3.2.0,M11.1.0", sizeof(p_cfg->timezone) - 1);

    FILE *p_file = fopen(p_path, "r");
    if (p_file == NULL)
    {
        ESP_LOGE(TAG, "open %s", p_path);
        return false;
    }
    fseek(p_file, 0, SEEK_END);
    long sz = ftell(p_file);
    fseek(p_file, 0, SEEK_SET);
    if (sz <= 0 || sz > 32768)
    {
        fclose(p_file);
        ESP_LOGE(TAG, "size");
        return false;
    }
    char *p_json = (char *)malloc((size_t)sz + 1);
    if (p_json == NULL)
    {
        fclose(p_file);
        return false;
    }
    size_t rd = fread(p_json, 1, (size_t)sz, p_file);
    fclose(p_file);
    p_json[rd] = '\0';

    cJSON *p_root = cJSON_Parse(p_json);
    free(p_json);
    if (p_root == NULL)
    {
        ESP_LOGE(TAG, "parse");
        return false;
    }

    cJSON *p_addr = cJSON_GetObjectItem(p_root, "address");
    cJSON *p_key = cJSON_GetObjectItem(p_root, "api_key");
    cJSON *p_tz = cJSON_GetObjectItem(p_root, "timezone");
    cJSON *p_poll = cJSON_GetObjectItem(p_root, "poll_seconds");
    cJSON *p_groups = cJSON_GetObjectItem(p_root, "groups");

    if (cJSON_IsString(p_addr))
    {
        strncpy(p_cfg->address, p_addr->valuestring, sizeof(p_cfg->address) - 1);
    }
    if (cJSON_IsString(p_key))
    {
        strncpy(p_cfg->api_key, p_key->valuestring, sizeof(p_cfg->api_key) - 1);
    }
    if (cJSON_IsString(p_tz))
    {
        strncpy(p_cfg->timezone, p_tz->valuestring, sizeof(p_cfg->timezone) - 1);
    }
    if (cJSON_IsNumber(p_poll) && p_poll->valueint > 0)
    {
        p_cfg->poll_seconds = p_poll->valueint;
    }

    bool ok = cJSON_IsArray(p_groups) && _parse_groups(p_groups, p_cfg);
    cJSON_Delete(p_root);
    if (ok)
    {
        ESP_LOGI(TAG, "%d groups", p_cfg->group_count);
    }
    else
    {
        ESP_LOGE(TAG, "groups");
    }
    return ok;
}

void td_config_tripupdates_url(const td_config_t *p_cfg, char *p_buf, size_t buf_len)
{
    if (p_cfg == NULL || p_buf == NULL || buf_len == 0)
    {
        return;
    }
    snprintf(p_buf,
             buf_len,
             "https://api.511.org/Transit/TripUpdates?api_key=%s&agency=SF",
             p_cfg->api_key);
}
