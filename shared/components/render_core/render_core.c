#include "render_core.h"
#include "fonts_gen.h"

#include <stdbool.h>
#include <string.h>
#include <ctype.h>

// Layout constants (absolute px, top-left origin) from board-spec.json.
#define k_margin_l   40
#define k_content_r  760
#define k_header_y   60     // header hairline rule
#define k_badge      42
#define k_badge_x    40
#define k_name_x     98
#define k_dir_x      292
#define k_next_redge 690    // right edge of the large "next" clock time
#define k_foll_redge 760    // right edge of the small "following" clock time
#define k_row_pitch  37     // between the two direction rows (spec 37.5)

static const int k_band_tops[5] = {78, 152, 227, 301, 376};

// ---- UTF-8 decode (ASCII + the few multibyte symbols we use) ----
static uint32_t _utf8_next(const char **pp)
{
    const uint8_t *p = (const uint8_t *)*pp;
    uint32_t cp;
    if (p[0] < 0x80) { cp = p[0]; *pp += 1; }
    else if ((p[0] & 0xE0) == 0xC0) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); *pp += 2; }
    else if ((p[0] & 0xF0) == 0xE0) { cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); *pp += 3; }
    else { cp = p[0]; *pp += 1; }
    return cp;
}

static const glyph_t *_find_glyph(const bitmap_font_t *p_font, uint32_t cp)
{
    for (uint16_t i = 0; i < p_font->glyph_count; i++)
    {
        if (p_font->glyphs[i].cp == cp)
        {
            return &p_font->glyphs[i];
        }
    }
    return NULL;
}

static void _blit(const bitmap_font_t *p_font, const glyph_t *p_g,
                  int pen_x, int baseline_y, epd_color_t color)
{
    int row_bytes = (p_g->w + 7) / 8;
    for (int row = 0; row < p_g->h; row++)
    {
        for (int col = 0; col < p_g->w; col++)
        {
            uint8_t byte = p_font->bitmap[p_g->off + row * row_bytes + (col >> 3)];
            if (byte & (0x80 >> (col & 7)))
            {
                epd_set_pixel(pen_x + p_g->left + col, baseline_y - p_g->top + row, color);
            }
        }
    }
}

static float _measure(const bitmap_font_t *p_font, const char *p_str, float tracking, bool upper)
{
    float w = 0;
    int n = 0;
    const char *p = p_str;
    while (*p)
    {
        uint32_t cp = _utf8_next(&p);
        if (upper && cp < 128) cp = (uint32_t)toupper((int)cp);
        const glyph_t *p_g = _find_glyph(p_font, cp);
        if (p_g) { w += p_g->advance + tracking; n++; }
    }
    if (n > 0) w -= tracking;
    return w;
}

// Draw text with baseline at (x, baseline_y); returns ending pen x.
static float _text(const bitmap_font_t *p_font, float x, int baseline_y,
                   const char *p_str, epd_color_t color, float tracking, bool upper)
{
    const char *p = p_str;
    while (*p)
    {
        uint32_t cp = _utf8_next(&p);
        if (upper && cp < 128) cp = (uint32_t)toupper((int)cp);
        const glyph_t *p_g = _find_glyph(p_font, cp);
        if (p_g)
        {
            _blit(p_font, p_g, (int)(x + 0.5f), baseline_y, color);
            x += p_g->advance + tracking;
        }
    }
    return x;
}

// Right-aligned text: right edge at redge_x, baseline at baseline_y.
static void _text_right(const bitmap_font_t *p_font, int redge_x, int baseline_y,
                        const char *p_str, epd_color_t color, float tracking)
{
    float w = _measure(p_font, p_str, tracking, false);
    _text(p_font, redge_x - w, baseline_y, p_str, color, tracking, false);
}

static void _fill_rect(int x, int y, int w, int h, epd_color_t color)
{
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++)
            epd_set_pixel(xx, yy, color);
}

static void _hline(int x0, int x1, int y, epd_color_t color)
{
    for (int x = x0; x <= x1; x++) epd_set_pixel(x, y, color);
}

static void _hline_dotted(int x0, int x1, int y, epd_color_t color)
{
    for (int x = x0; x <= x1; x += 2) epd_set_pixel(x, y, color);
}

static void _draw_badge(int bt, const rc_group_t *p_g)
{
    int by = bt + 16;
    _fill_rect(k_badge_x, by, k_badge, k_badge, p_g->color);
    epd_color_t glyph_col = (p_g->color == EPD_YELLOW) ? EPD_BLACK : EPD_WHITE;
    float rw = _measure(&font_badge_23, p_g->route, 0.0f, false);
    const glyph_t *p_first = _find_glyph(&font_badge_23, (uint32_t)p_g->route[0]);
    int cx = k_badge_x + k_badge / 2;
    int cy = by + k_badge / 2;
    int base_y = cy + (p_first ? p_first->h / 2 : 8);
    _text(&font_badge_23, cx - rw / 2.0f, base_y, p_g->route, glyph_col, 0.0f, false);
}

// Render one direction row at vertical offset roff within the band.
static void _draw_dir(int bt, int roff, const rc_dir_t *p_dir)
{
    if (!p_dir->label) return;

    int label_base = bt + roff + 10 + font_dir_12.ascent;
    _text(&font_dir_12, k_dir_x, label_base, p_dir->label, EPD_BLACK, 1.44f, true);

    if (p_dir->next && p_dir->next[0])
    {
        int next_base = bt + roff + font_time_30.ascent;
        _text_right(&font_time_30, k_next_redge, next_base, p_dir->next, EPD_BLACK, -0.6f);
    }
    if (p_dir->following && p_dir->following[0])
    {
        int foll_base = bt + roff + 13 + font_time_16.ascent;
        _text_right(&font_time_16, k_foll_redge, foll_base, p_dir->following, EPD_BLACK, -0.16f);
    }
}

static void _draw_group(int bt, const rc_group_t *p_g, bool top_rule)
{
    if (top_rule)
    {
        _hline(k_margin_l, k_content_r, bt, EPD_BLACK);
    }

    _draw_badge(bt, p_g);

    int name_base = bt + 25 + font_name_22.ascent;
    _text(&font_name_22, k_name_x, name_base, p_g->name, EPD_BLACK, -0.33f, false);

    // Dotted divider between the two direction rows.
    _hline_dotted(k_dir_x, k_content_r, bt + 37, EPD_BLACK);

    _draw_dir(bt, 0, &p_g->dir_a);
    _draw_dir(bt, k_row_pitch, &p_g->dir_b);
}

void rc_render_board(const rc_board_t *p_board)
{
    epd_clear(EPD_WHITE);

    // Header.
    int addr_base = 28 + font_addr_13.ascent;
    _text(&font_addr_13, k_margin_l, addr_base, p_board->address, EPD_BLACK, 4.42f, true);
    int now_base = 29 + font_now_11.ascent;
    _text_right(&font_now_11, k_foll_redge, now_base, p_board->now_stamp, EPD_BLACK, 1.98f);
    _hline(k_margin_l, k_content_r, k_header_y, EPD_BLACK);

    // Five route groups; separator rule on top of groups 2..5.
    for (int i = 0; i < p_board->group_count && i < 5; i++)
    {
        _draw_group(k_band_tops[i], &p_board->groups[i], i > 0);
    }
}
