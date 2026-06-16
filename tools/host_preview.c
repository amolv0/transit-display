// Host harness: compile the real render_core against a stub framebuffer and dump
// a PPM, so we can preview the firmware's exact output without hardware.
#include <stdio.h>
#include <stdint.h>
#include "epd_driver.h"
#include "render_core.h"

#define W 800
#define H 480

static uint8_t g_rgb[H][W][3];

static void put(int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    if (x < 0 || x >= W || y < 0 || y >= H) return;
    g_rgb[y][x][0] = r; g_rgb[y][x][1] = g; g_rgb[y][x][2] = b;
}

// --- stub epd_driver (logical orientation, no rotation/packing) ---
esp_err_t epd_init(void) { return ESP_OK; }
void epd_set_rotation(epd_rotate_t r) { (void)r; }
esp_err_t epd_refresh(void) { return ESP_OK; }
void epd_sleep(void) {}
uint8_t *epd_framebuffer(void) { return NULL; }

void epd_clear(epd_color_t c)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            put(x, y, c == EPD_BLACK ? 0 : 255, c == EPD_BLACK ? 0 : 255, c == EPD_BLACK ? 0 : 255);
}

void epd_set_pixel(uint16_t x, uint16_t y, epd_color_t c)
{
    switch (c)
    {
    case EPD_BLACK:  put(x, y, 0, 0, 0); break;
    case EPD_WHITE:  put(x, y, 255, 255, 255); break;
    case EPD_YELLOW: put(x, y, 245, 197, 66); break;
    case EPD_RED:    put(x, y, 232, 56, 79); break;
    case EPD_BLUE:   put(x, y, 59, 125, 216); break;
    case EPD_GREEN:  put(x, y, 76, 175, 80); break;
    }
}

#define MD "\xC2\xB7"  // middot

int main(void)
{
    const rc_group_t groups[] = {
        {"N", "Judah", EPD_BLUE,
         {"OUTBOUND " MD " OCEAN BEACH", "10:46", "10:58"},
         {"INBOUND " MD " CALTRAIN",     "10:51", "11:04"}},
        {"T", "Third", EPD_RED,
         {"OUTBOUND " MD " SUNNYDALE", "10:45", "10:56"},
         {"INBOUND " MD " CASTRO",     "10:49", "11:01"}},
        {"15", "Bayview Hunters", EPD_GREEN,
         {"NORTHBOUND " MD " NORTH BEACH", "10:48", "11:03"},
         {"SOUTHBOUND " MD " BAYVIEW",     "10:53", "11:08"}},
        {"30", "Stockton", EPD_YELLOW,
         {"NORTHBOUND " MD " MARINA",  "11:00", "11:15"},
         {"SOUTHBOUND " MD " CALTRAIN", "10:54", "11:09"}},
        {"45", "Union\xE2\x80\x93Stockton", EPD_YELLOW,
         {"NORTHBOUND " MD " UNION/STOCKTON", "10:50", "11:05"},
         {"SOUTHBOUND " MD " CALTRAIN",       "11:01", "11:16"}},
    };
    rc_board_t board = {"250 KING ST", "NOW 10:42", groups, 5};
    rc_render_board(&board);

    FILE *f = fopen("/tmp/fw_preview.ppm", "wb");
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(g_rgb, 1, sizeof(g_rgb), f);
    fclose(f);
    printf("wrote /tmp/fw_preview.ppm\n");
    return 0;
}
