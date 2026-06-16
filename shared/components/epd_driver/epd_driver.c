#include "epd_driver.h"

#include <string.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"

static const char *TAG = "epd";

// AXP2101 PMIC: the e-paper power rails (ALDO3 + ALDO4 @ 3.3V) must be enabled
// before the panel will refresh. The factory firmware does this; we must too.
#define k_pmic_sda   GPIO_NUM_47
#define k_pmic_scl   GPIO_NUM_48
#define k_pmic_addr  0x34
#define k_axp_aldo3_vol 0x94
#define k_axp_aldo4_vol 0x95
#define k_axp_ldo_en    0x90
#define k_axp_3v3       0x1C  // (3300 - 500) / 100

static void _pmic_init(void)
{
    i2c_master_bus_handle_t bus = i2c_bus_get();
    if (bus == NULL)
    {
        ESP_LOGW(TAG, "pmic no bus");
        return;
    }
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = k_pmic_addr,
        .scl_speed_hz = 300000,
    };
    i2c_master_dev_handle_t dev;
    if (i2c_master_bus_add_device(bus, &dev_cfg, &dev) != ESP_OK)
    {
        ESP_LOGW(TAG, "pmic dev");
        return;
    }

    // Set ALDO3 and ALDO4 to 3.3V.
    uint8_t w3[2] = {k_axp_aldo3_vol, k_axp_3v3};
    uint8_t w4[2] = {k_axp_aldo4_vol, k_axp_3v3};
    i2c_master_transmit(dev, w3, 2, 100);
    i2c_master_transmit(dev, w4, 2, 100);

    // Enable ALDO3 (bit2) + ALDO4 (bit3), preserving the other rails.
    uint8_t reg = k_axp_ldo_en;
    uint8_t en = 0;
    if (i2c_master_transmit_receive(dev, &reg, 1, &en, 1, 100) == ESP_OK)
    {
        en |= (1 << 2) | (1 << 3);
        uint8_t we[2] = {k_axp_ldo_en, en};
        i2c_master_transmit(dev, we, 2, 100);
        ESP_LOGI(TAG, "pmic ldo_en=0x%02x", en);
    }
    else
    {
        ESP_LOGW(TAG, "pmic read");
    }

    vTaskDelay(pdMS_TO_TICKS(100)); // let rails settle
}

// Pin map for the PhotoPainter (from the board BSP).
#define k_pin_dc   GPIO_NUM_8
#define k_pin_cs   GPIO_NUM_9
#define k_pin_sck  GPIO_NUM_10
#define k_pin_mosi GPIO_NUM_11
#define k_pin_rst  GPIO_NUM_12
#define k_pin_busy GPIO_NUM_13

#define k_spi_host       SPI3_HOST
#define k_spi_clock_hz   (10 * 1000 * 1000)
#define k_spi_chunk      5000U

// Packed framebuffer: 2 pixels per byte, so width is halved.
#define k_disp_width  (EPD_WIDTH / 2)
#define k_disp_height (EPD_HEIGHT)
#define k_fb_size     (k_disp_width * k_disp_height)

static spi_device_handle_t m_spi;
static uint8_t            *mp_fb;
static epd_rotate_t        m_rotate = EPD_ROTATE_180;

static inline void _rst(bool level) { gpio_set_level(k_pin_rst, level); }
static inline void _dc(bool level)  { gpio_set_level(k_pin_dc, level); }
static inline void _cs(bool level)  { gpio_set_level(k_pin_cs, level); }

// Busy pin reads high when the panel is ready. Bounded so a stuck panel can never
// hang the device forever; logs elapsed time and whether it timed out.
static void _wait_busy(void)
{
    const int k_timeout_ms = 35000;
    int waited = 0;
    while (gpio_get_level(k_pin_busy) == 0)
    {
        vTaskDelay(pdMS_TO_TICKS(10));
        waited += 10;
        if (waited >= k_timeout_ms)
        {
            ESP_LOGW(TAG, "busy timeout");
            return;
        }
    }
}

static void _reset(void)
{
    _rst(true);
    vTaskDelay(pdMS_TO_TICKS(50));
    _rst(false);
    vTaskDelay(pdMS_TO_TICKS(20));
    _rst(true);
    vTaskDelay(pdMS_TO_TICKS(50));
}

static void _spi_write(uint8_t byte)
{
    spi_transaction_t t = {0};
    t.length = 8;
    t.tx_buffer = &byte;
    ESP_ERROR_CHECK(spi_device_polling_transmit(m_spi, &t));
}

static void _cmd(uint8_t reg)
{
    _dc(false);
    _cs(false);
    _spi_write(reg);
    _cs(true);
}

static void _data(uint8_t data)
{
    _dc(true);
    _cs(false);
    _spi_write(data);
    _cs(true);
}

static void _data_buf(const uint8_t *p_data, int len)
{
    _dc(true);
    _cs(false);
    const uint8_t *p_ptr = p_data;
    int chunks = len / k_spi_chunk;
    int rem = len % k_spi_chunk;
    spi_transaction_t t = {0};
    while (chunks--)
    {
        t.length = 8 * k_spi_chunk;
        t.tx_buffer = p_ptr;
        ESP_ERROR_CHECK(spi_device_polling_transmit(m_spi, &t));
        p_ptr += k_spi_chunk;
    }
    if (rem)
    {
        t.length = 8 * rem;
        t.tx_buffer = p_ptr;
        ESP_ERROR_CHECK(spi_device_polling_transmit(m_spi, &t));
    }
    _cs(true);
}

static void _turn_on_display(void)
{
    ESP_LOGI(TAG, "turn_on: power_on");
    _cmd(0x04); // POWER_ON
    _wait_busy();

    ESP_LOGI(TAG, "turn_on: cfg");
    _cmd(0x06);
    _data(0x6F);
    _data(0x1F);
    _data(0x17);
    _data(0x49);

    ESP_LOGI(TAG, "turn_on: refresh");
    _cmd(0x12); // DISPLAY_REFRESH
    _data(0x00);
    _wait_busy();

    ESP_LOGI(TAG, "turn_on: power_off");
    _cmd(0x02); // POWER_OFF
    _data(0x00);
    _wait_busy();
    ESP_LOGI(TAG, "turn_on: done");
}

static void _panel_init_sequence(void)
{
    _reset();
    _wait_busy();
    vTaskDelay(pdMS_TO_TICKS(50));

    _cmd(0xAA);
    _data(0x49); _data(0x55); _data(0x20); _data(0x08); _data(0x09); _data(0x18);

    _cmd(0x01); _data(0x3F);
    _cmd(0x00); _data(0x5F); _data(0x69);
    _cmd(0x03); _data(0x00); _data(0x54); _data(0x00); _data(0x44);
    _cmd(0x05); _data(0x40); _data(0x1F); _data(0x1F); _data(0x2C);
    _cmd(0x06); _data(0x6F); _data(0x1F); _data(0x17); _data(0x49);
    _cmd(0x08); _data(0x6F); _data(0x1F); _data(0x1F); _data(0x22);
    _cmd(0x30); _data(0x03);
    _cmd(0x50); _data(0x3F);
    _cmd(0x60); _data(0x02); _data(0x00);
    _cmd(0x61); _data(0x03); _data(0x20); _data(0x01); _data(0xE0);
    _cmd(0x84); _data(0x01);
    _cmd(0xE3); _data(0x2F);

    _cmd(0x04); // POWER_ON
    _wait_busy();
}

esp_err_t epd_init(void)
{
    esp_err_t ret = ESP_OK;

    ESP_RETURN_ON_ERROR(i2c_bus_init(), TAG, "i2c");
    _pmic_init(); // enable e-paper power rails before anything else

    mp_fb = heap_caps_malloc(k_fb_size, MALLOC_CAP_SPIRAM);
    ESP_RETURN_ON_FALSE(mp_fb != NULL, ESP_ERR_NO_MEM, TAG, "fb alloc");

    spi_bus_config_t buscfg = {
        .miso_io_num = -1,
        .mosi_io_num = k_pin_mosi,
        .sclk_io_num = k_pin_sck,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = EPD_WIDTH * EPD_HEIGHT,
    };
    ESP_GOTO_ON_ERROR(spi_bus_initialize(k_spi_host, &buscfg, SPI_DMA_CH_AUTO),
                      fail, TAG, "spi bus");

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = k_spi_clock_hz,
        .mode = 0,
        .spics_io_num = -1, // CS driven manually
        .queue_size = 7,
        .flags = SPI_DEVICE_HALFDUPLEX,
    };
    ESP_GOTO_ON_ERROR(spi_bus_add_device(k_spi_host, &devcfg, &m_spi),
                      fail, TAG, "spi dev");

    gpio_config_t out_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << k_pin_rst) | (1ULL << k_pin_dc) | (1ULL << k_pin_cs),
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_GOTO_ON_ERROR(gpio_config(&out_conf), fail, TAG, "gpio out");

    gpio_config_t in_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << k_pin_busy),
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_GOTO_ON_ERROR(gpio_config(&in_conf), fail, TAG, "gpio in");

    _rst(true);
    _panel_init_sequence();
    epd_clear(EPD_WHITE);
    ESP_LOGI(TAG, "init ok");
    return ESP_OK;

fail:
    heap_caps_free(mp_fb);
    mp_fb = NULL;
    return ret;
}

void epd_set_rotation(epd_rotate_t rotate) { m_rotate = rotate; }

void epd_clear(epd_color_t color)
{
    uint8_t packed = (uint8_t)((color << 4) | color);
    memset(mp_fb, packed, k_fb_size);
}

void epd_set_pixel(uint16_t x, uint16_t y, epd_color_t color)
{
    uint16_t px = x, py = y;
    switch (m_rotate)
    {
    case EPD_ROTATE_0:                                            break;
    case EPD_ROTATE_90:  px = EPD_WIDTH - y - 1;  py = x;         break;
    case EPD_ROTATE_180: px = EPD_WIDTH - x - 1;  py = EPD_HEIGHT - y - 1; break;
    case EPD_ROTATE_270: px = y;                  py = EPD_HEIGHT - x - 1; break;
    default: return;
    }
    if (px >= EPD_WIDTH || py >= EPD_HEIGHT)
    {
        return;
    }

    uint32_t addr = px / 2 + py * k_disp_width;
    uint8_t cur = mp_fb[addr];
    cur &= ~(0xF0 >> ((px % 2) * 4));
    mp_fb[addr] = cur | ((color << 4) >> ((px % 2) * 4));
}

esp_err_t epd_refresh(void)
{
    ESP_RETURN_ON_FALSE(mp_fb != NULL, ESP_ERR_INVALID_STATE, TAG, "no fb");
    ESP_LOGI(TAG, "refresh: send buf");
    _cmd(0x10);
    _data_buf(mp_fb, k_fb_size);
    ESP_LOGI(TAG, "refresh: buf sent");
    _turn_on_display();
    return ESP_OK;
}

void epd_sleep(void)
{
    _cmd(0x07); // DEEP_SLEEP
    _data(0xA5);
}

uint8_t *epd_framebuffer(void) { return mp_fb; }
