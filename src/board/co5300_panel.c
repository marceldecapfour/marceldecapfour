#include <stdlib.h>
#include <sys/cdefs.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_lcd_panel_interface.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_commands.h"
#include "esp_log.h"

#include "co5300_panel.h"

#define LCD_OPCODE_WRITE_CMD (0x02ULL)
#define LCD_OPCODE_WRITE_COLOR (0x32ULL)

static const char *TAG = "co5300";

typedef struct {
    esp_lcd_panel_t base;
    esp_lcd_panel_io_handle_t io;
    int reset_gpio_num;
    uint8_t fb_bits_per_pixel;
    uint8_t madctl_val;
    uint8_t colmod_val;
    const co5300_lcd_init_cmd_t *init_cmds;
    uint16_t init_cmds_size;
    struct {
        unsigned int use_qspi_interface : 1;
        unsigned int reset_level : 1;
    } flags;
} co5300_panel_t;

static esp_err_t panel_co5300_del(esp_lcd_panel_t *panel)
{
    co5300_panel_t *p = __containerof(panel, co5300_panel_t, base);
    if (p->reset_gpio_num >= 0) {
        gpio_reset_pin(p->reset_gpio_num);
    }
    free(p);
    return ESP_OK;
}

static esp_err_t tx_param(co5300_panel_t *p, esp_lcd_panel_io_handle_t io, int lcd_cmd, const void *param, size_t param_size)
{
    if (p->flags.use_qspi_interface) {
        lcd_cmd &= 0xff;
        lcd_cmd <<= 8;
        lcd_cmd |= LCD_OPCODE_WRITE_CMD << 24;
    }
    return esp_lcd_panel_io_tx_param(io, lcd_cmd, param, param_size);
}

static esp_err_t tx_color(co5300_panel_t *p, esp_lcd_panel_io_handle_t io, int lcd_cmd, const void *param, size_t param_size)
{
    if (p->flags.use_qspi_interface) {
        lcd_cmd &= 0xff;
        lcd_cmd <<= 8;
        lcd_cmd |= LCD_OPCODE_WRITE_COLOR << 24;
    }
    return esp_lcd_panel_io_tx_color(io, lcd_cmd, param, param_size);
}

static esp_err_t panel_co5300_reset(esp_lcd_panel_t *panel)
{
    co5300_panel_t *p = __containerof(panel, co5300_panel_t, base);
    if (p->reset_gpio_num >= 0) {
        gpio_set_level(p->reset_gpio_num, p->flags.reset_level);
        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_set_level(p->reset_gpio_num, !p->flags.reset_level);
        vTaskDelay(pdMS_TO_TICKS(150));
    } else {
        ESP_RETURN_ON_ERROR(tx_param(p, p->io, LCD_CMD_SWRESET, NULL, 0), TAG, "send command failed");
        vTaskDelay(pdMS_TO_TICKS(80));
    }
    return ESP_OK;
}

static esp_err_t panel_co5300_init(esp_lcd_panel_t *panel)
{
    co5300_panel_t *p = __containerof(panel, co5300_panel_t, base);
    esp_lcd_panel_io_handle_t io = p->io;

    ESP_RETURN_ON_ERROR(tx_param(p, io, LCD_CMD_MADCTL, (uint8_t[]){p->madctl_val}, 1), TAG, "send command failed");
    ESP_RETURN_ON_ERROR(tx_param(p, io, LCD_CMD_COLMOD, (uint8_t[]){p->colmod_val}, 1), TAG, "send command failed");

    for (int i = 0; i < p->init_cmds_size; i++) {
        ESP_RETURN_ON_ERROR(tx_param(p, io, p->init_cmds[i].cmd, p->init_cmds[i].data, p->init_cmds[i].data_bytes), TAG, "send command failed");
        vTaskDelay(pdMS_TO_TICKS(p->init_cmds[i].delay_ms));
    }
    return ESP_OK;
}

static esp_err_t panel_co5300_draw_bitmap(esp_lcd_panel_t *panel, int x_start, int y_start, int x_end, int y_end, const void *color_data)
{
    co5300_panel_t *p = __containerof(panel, co5300_panel_t, base);
    assert((x_start < x_end) && (y_start < y_end));
    esp_lcd_panel_io_handle_t io = p->io;

    ESP_RETURN_ON_ERROR(tx_param(p, io, LCD_CMD_CASET, (uint8_t[]){
        (x_start >> 8) & 0xFF, x_start & 0xFF, ((x_end - 1) >> 8) & 0xFF, (x_end - 1) & 0xFF,
    }, 4), TAG, "send command failed");
    ESP_RETURN_ON_ERROR(tx_param(p, io, LCD_CMD_RASET, (uint8_t[]){
        (y_start >> 8) & 0xFF, y_start & 0xFF, ((y_end - 1) >> 8) & 0xFF, (y_end - 1) & 0xFF,
    }, 4), TAG, "send command failed");

    size_t len = (x_end - x_start) * (y_end - y_start) * p->fb_bits_per_pixel / 8;
    tx_color(p, io, LCD_CMD_RAMWR, color_data, len);
    return ESP_OK;
}

static esp_err_t panel_co5300_invert_color(esp_lcd_panel_t *panel, bool invert_color_data)
{
    co5300_panel_t *p = __containerof(panel, co5300_panel_t, base);
    int command = invert_color_data ? LCD_CMD_INVON : LCD_CMD_INVOFF;
    ESP_RETURN_ON_ERROR(tx_param(p, p->io, command, NULL, 0), TAG, "send command failed");
    return ESP_OK;
}

static esp_err_t panel_co5300_mirror(esp_lcd_panel_t *panel, bool mirror_x, bool mirror_y)
{
    co5300_panel_t *p = __containerof(panel, co5300_panel_t, base);
    if (mirror_x) {
        p->madctl_val |= BIT(6);
    } else {
        p->madctl_val &= ~BIT(6);
    }
    ESP_RETURN_ON_ERROR(tx_param(p, p->io, LCD_CMD_MADCTL, (uint8_t[]){p->madctl_val}, 1), TAG, "send command failed");
    return ESP_OK;
}

static esp_err_t panel_co5300_swap_xy(esp_lcd_panel_t *panel, bool swap_axes)
{
    co5300_panel_t *p = __containerof(panel, co5300_panel_t, base);
    if (swap_axes) {
        p->madctl_val |= BIT(5);
    } else {
        p->madctl_val &= ~BIT(5);
    }
    ESP_RETURN_ON_ERROR(tx_param(p, p->io, LCD_CMD_MADCTL, (uint8_t[]){p->madctl_val}, 1), TAG, "send command failed");
    return ESP_OK;
}

static esp_err_t panel_co5300_set_gap(esp_lcd_panel_t *panel, int x_gap, int y_gap)
{
    return ESP_OK;
}

static esp_err_t panel_co5300_disp_on_off(esp_lcd_panel_t *panel, bool off)
{
    co5300_panel_t *p = __containerof(panel, co5300_panel_t, base);
    int command = off ? LCD_CMD_DISPOFF : LCD_CMD_DISPON;
    ESP_RETURN_ON_ERROR(tx_param(p, p->io, command, NULL, 0), TAG, "send command failed");
    return ESP_OK;
}

esp_err_t esp_lcd_new_panel_co5300(const esp_lcd_panel_io_handle_t io, const esp_lcd_panel_dev_config_t *panel_dev_config, esp_lcd_panel_handle_t *ret_panel)
{
    ESP_RETURN_ON_FALSE(io && panel_dev_config && ret_panel, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    esp_err_t ret = ESP_OK;
    co5300_panel_t *p = calloc(1, sizeof(co5300_panel_t));
    ESP_RETURN_ON_FALSE(p, ESP_ERR_NO_MEM, TAG, "no mem for co5300 panel");

    if (panel_dev_config->reset_gpio_num >= 0) {
        gpio_config_t io_conf = {
            .mode = GPIO_MODE_OUTPUT,
            .pin_bit_mask = 1ULL << panel_dev_config->reset_gpio_num,
        };
        ESP_GOTO_ON_ERROR(gpio_config(&io_conf), err, TAG, "configure GPIO for RST line failed");
    }

    switch (panel_dev_config->rgb_ele_order) {
    case LCD_RGB_ELEMENT_ORDER_RGB:
        p->madctl_val = 0;
        break;
    case LCD_RGB_ELEMENT_ORDER_BGR:
        p->madctl_val |= LCD_CMD_BGR_BIT;
        break;
    default:
        ESP_GOTO_ON_FALSE(false, ESP_ERR_NOT_SUPPORTED, err, TAG, "unsupported color element order");
        break;
    }

    switch (panel_dev_config->bits_per_pixel) {
    case 16:
        p->colmod_val = 0x55;
        p->fb_bits_per_pixel = 16;
        break;
    default:
        ESP_GOTO_ON_FALSE(false, ESP_ERR_NOT_SUPPORTED, err, TAG, "unsupported pixel width");
        break;
    }

    p->io = io;
    p->reset_gpio_num = panel_dev_config->reset_gpio_num;
    co5300_vendor_config_t *vendor_config = (co5300_vendor_config_t *)panel_dev_config->vendor_config;
    if (vendor_config) {
        p->init_cmds = vendor_config->init_cmds;
        p->init_cmds_size = vendor_config->init_cmds_size;
        p->flags.use_qspi_interface = vendor_config->flags.use_qspi_interface;
    }
    p->flags.reset_level = panel_dev_config->flags.reset_active_high;
    p->base.del = panel_co5300_del;
    p->base.reset = panel_co5300_reset;
    p->base.init = panel_co5300_init;
    p->base.draw_bitmap = panel_co5300_draw_bitmap;
    p->base.invert_color = panel_co5300_invert_color;
    p->base.set_gap = panel_co5300_set_gap;
    p->base.mirror = panel_co5300_mirror;
    p->base.swap_xy = panel_co5300_swap_xy;
    p->base.disp_on_off = panel_co5300_disp_on_off;
    *ret_panel = &(p->base);
    return ESP_OK;

err:
    free(p);
    return ret;
}
