#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Panel geometry for the 7.3" E Ink Spectra 6 (E6) on the PhotoPainter.
#define EPD_WIDTH  800
#define EPD_HEIGHT 480

// Spectra 6 color indices. These are the panel's native 4-bit codes (verified
// against the 7.3" e-Paper HAT (E) datasheet and the stock firmware BMP loader).
// NOTE: index 4 is unused by the panel; green is 6, not 4.
typedef enum
{
    EPD_BLACK  = 0x0,
    EPD_WHITE  = 0x1,
    EPD_YELLOW = 0x2,
    EPD_RED    = 0x3,
    EPD_BLUE   = 0x5,
    EPD_GREEN  = 0x6,
} epd_color_t;

// Display rotation in degrees (0/90/180/270). The PhotoPainter mounts the panel
// such that 180 is the natural landscape orientation for the wood frame.
typedef enum
{
    EPD_ROTATE_0   = 0,
    EPD_ROTATE_90  = 90,
    EPD_ROTATE_180 = 180,
    EPD_ROTATE_270 = 270,
} epd_rotate_t;

// Initialize SPI bus, GPIO, allocate the packed framebuffer in PSRAM, and run the
// panel power-on/init command sequence. Safe to call once at boot.
esp_err_t epd_init(void);

// Set the rotation applied by epd_set_pixel (default EPD_ROTATE_180).
void epd_set_rotation(epd_rotate_t rotate);

// Fill the entire framebuffer with a single color (does not refresh the panel).
void epd_clear(epd_color_t color);

// Plot one pixel into the framebuffer at logical (x, y) after rotation.
void epd_set_pixel(uint16_t x, uint16_t y, epd_color_t color);

// Push the framebuffer to the panel and run the ~12s full refresh. Blocking.
esp_err_t epd_refresh(void);

// Put the panel into deep sleep (lowest power; call before MCU sleep).
void epd_sleep(void);

// Direct access to the packed framebuffer (dispwidth*dispheight bytes, 2 px/byte).
uint8_t *epd_framebuffer(void);

#ifdef __cplusplus
}
#endif
