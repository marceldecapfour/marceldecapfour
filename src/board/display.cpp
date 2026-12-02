#include <Arduino.h>
#include <lvgl.h>
#include <esp_lcd_panel_io.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <driver/spi_common.h>
#include <driver/gpio.h>
#include "config.h"
#include "display.h"

#define LVGL_TICK_PERIOD_MS 2
#define FB_BYTES (LCD_H_RES * LCD_V_RES / 8)

static esp_lcd_panel_io_handle_t io_handle = NULL;
static uint8_t *fb = NULL;

static void lcd_cmd(uint8_t cmd) {
    esp_lcd_panel_io_tx_param(io_handle, cmd, NULL, 0);
}

static void lcd_data(const uint8_t *data, size_t len) {
    esp_lcd_panel_io_tx_param(io_handle, -1, data, len);
}

static void lcd_reset() {
    gpio_set_level((gpio_num_t)PIN_LCD_RST, 1);
    delay(50);
    gpio_set_level((gpio_num_t)PIN_LCD_RST, 0);
    delay(20);
    gpio_set_level((gpio_num_t)PIN_LCD_RST, 1);
    delay(50);
}

static void st7305_init() {
    lcd_reset();
    lcd_cmd(0xD6); { const uint8_t d[] = {0x17, 0x02}; lcd_data(d, 2); }
    lcd_cmd(0xD1); { const uint8_t d[] = {0x01}; lcd_data(d, 1); }
    lcd_cmd(0xC0); { const uint8_t d[] = {0x11, 0x04}; lcd_data(d, 2); }
    lcd_cmd(0xC1); { const uint8_t d[] = {0x69, 0x69, 0x69, 0x69}; lcd_data(d, 4); }
    lcd_cmd(0xC2); { const uint8_t d[] = {0x19, 0x19, 0x19, 0x19}; lcd_data(d, 4); }
    lcd_cmd(0xC4); { const uint8_t d[] = {0x4B, 0x4B, 0x4B, 0x4B}; lcd_data(d, 4); }
    lcd_cmd(0xC5); { const uint8_t d[] = {0x19, 0x19, 0x19}; lcd_data(d, 3); }
    lcd_cmd(0xD8); { const uint8_t d[] = {0x80, 0xE9}; lcd_data(d, 2); }
    lcd_cmd(0xB2); { const uint8_t d[] = {0x02}; lcd_data(d, 1); }
    lcd_cmd(0xB3); { const uint8_t d[] = {0xE5, 0xF6, 0x05, 0x46, 0x77, 0x77, 0x77, 0x76, 0x45}; lcd_data(d, 9); }
    lcd_cmd(0xB4); { const uint8_t d[] = {0x05, 0x46, 0x77, 0x77, 0x77, 0x76, 0x45}; lcd_data(d, 7); }
    lcd_cmd(0xB2); { const uint8_t d[] = {0x32, 0x03, 0x1F}; lcd_data(d, 3); }
    lcd_cmd(0xB7); { const uint8_t d[] = {0x13}; lcd_data(d, 1); }
    lcd_cmd(0xB0); { const uint8_t d[] = {0x64}; lcd_data(d, 1); }
    lcd_cmd(0x11);
    delay(200);
    lcd_cmd(0xC9); { const uint8_t d[] = {0x00}; lcd_data(d, 1); }
    lcd_cmd(0x36); { const uint8_t d[] = {0x48}; lcd_data(d, 1); }
    lcd_cmd(0x3A); { const uint8_t d[] = {0x11}; lcd_data(d, 1); }
    lcd_cmd(0xC9); { const uint8_t d[] = {0x20}; lcd_data(d, 1); }
    lcd_cmd(0xB8); { const uint8_t d[] = {0x29}; lcd_data(d, 1); }
    lcd_cmd(0x21);
    lcd_cmd(0x2A); { const uint8_t d[] = {0x12, 0x2B}; lcd_data(d, 2); }
    lcd_cmd(0x2B); { const uint8_t d[] = {0x00, 0xC7}; lcd_data(d, 2); }
    lcd_cmd(0x2C); { const uint8_t d[] = {0x00, 0xC7}; lcd_data(d, 2); }
    lcd_cmd(0x35); { const uint8_t d[] = {0x00}; lcd_data(d, 1); }
    lcd_cmd(0xD0); { const uint8_t d[] = {0xFF}; lcd_data(d, 1); }
    lcd_cmd(0x38); { const uint8_t d[] = {0x29}; lcd_data(d, 1); }
    memset(fb, 0xFF, FB_BYTES);
}

static void disp_flush(lv_display_t *d, const lv_area_t *area, uint8_t *px) {
    const uint16_t *buf = (const uint16_t *)px;
    int32_t w = lv_area_get_width(area);
    for (int32_t y = area->y1; y <= area->y2; y++) {
        for (int32_t x = area->x1; x <= area->x2; x++) {
            uint32_t idx = (uint32_t)(x >> 2) * (LCD_H_RES >> 2) + (uint32_t)(y >> 1);
            uint8_t bit = 7 - (uint8_t)(((x & 3) << 1) | (y & 1));
            uint8_t mask = 1 << bit;
            if (buf[(y - area->y1) * w + (x - area->x1)] < 0x7FFF) fb[idx] &= ~mask;
            else fb[idx] |= mask;
        }
    }
    lcd_cmd(0x2A); { const uint8_t d[] = {0x12, 0x2B}; lcd_data(d, 2); }
    lcd_cmd(0x2B); { const uint8_t d[] = {0x00, 0xC7}; lcd_data(d, 2); }
    lcd_cmd(0x2C);
    esp_lcd_panel_io_tx_color(io_handle, -1, fb, FB_BYTES);
    lv_display_flush_ready(d);
}

static void tick_cb(void *arg) {
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

void display_init() {
    fb = (uint8_t *)heap_caps_malloc(FB_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    spi_bus_config_t buscfg = {};
    buscfg.miso_io_num = -1;
    buscfg.mosi_io_num = PIN_LCD_MOSI;
    buscfg.sclk_io_num = PIN_LCD_SCLK;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = FB_BYTES;
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_spi_config_t io_config = {};
    io_config.dc_gpio_num = PIN_LCD_DC;
    io_config.cs_gpio_num = PIN_LCD_CS;
    io_config.pclk_hz = LCD_SPI_PCLK_HZ;
    io_config.lcd_cmd_bits = 8;
    io_config.lcd_param_bits = 8;
    io_config.spi_mode = 0;
    io_config.trans_queue_depth = 10;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST, &io_config, &io_handle));

    gpio_config_t rst_conf = {};
    rst_conf.intr_type = GPIO_INTR_DISABLE;
    rst_conf.mode = GPIO_MODE_OUTPUT;
    rst_conf.pin_bit_mask = (1ULL << PIN_LCD_RST);
    rst_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    rst_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&rst_conf));

    st7305_init();

    lv_init();
    lv_display_t *disp = lv_display_create(LCD_H_RES, LCD_V_RES);
    lv_display_set_flush_cb(disp, disp_flush);
    size_t buf_size = LCD_H_RES * LCD_V_RES * sizeof(lv_color_t);
    uint8_t *lv_buf = (uint8_t *)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    lv_display_set_buffers(disp, lv_buf, NULL, buf_size, LV_DISPLAY_RENDER_MODE_FULL);

    esp_timer_create_args_t tick_args = {};
    tick_args.callback = tick_cb;
    tick_args.name = "lv_tick";
    esp_timer_handle_t tick_timer = NULL;
    ESP_ERROR_CHECK(esp_timer_create(&tick_args, &tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tick_timer, LVGL_TICK_PERIOD_MS * 1000));
}

void display_set_brightness(uint8_t pct) {
    (void)pct;
}
