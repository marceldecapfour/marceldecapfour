#include <Arduino.h>
#include <lvgl.h>
#include <math.h>
#include <string.h>
#include "config.h"
#include "protocol.h"
#include "board/pmic.h"
#include "ui.h"

#define LINK_TIMEOUT_MS 3000
#define LIDAR_PX_PER_M 40.0f
#define PAGE_W LCD_H_RES
#define PAGE_H (LCD_V_RES - 44)
#define NB_PAGES 3

static lv_obj_t *lbl_link;
static lv_obj_t *lbl_top_batt;
static lv_obj_t *lbl_top_esp;
static lv_obj_t *pages;
static lv_obj_t *dots[NB_PAGES];
static lv_obj_t *lidar_canvas;
static lv_obj_t *lbl_lidar_info;
static lv_obj_t *arc_batt;
static lv_obj_t *lbl_batt_v;
static lv_obj_t *lbl_batt_status;
static lv_obj_t *lbl_batt_esp;
static lv_obj_t *log_list;
static uint8_t lidar_buf[LIDAR_CANVAS_SIZE * LIDAR_CANVAS_SIZE * 2];

static lv_color_t level_color(uint8_t level) {
    switch (level) {
    case 1: return lv_color_hex(0x8A8A8A);
    case 2: return lv_color_hex(0x4CAF50);
    case 4: return lv_color_hex(0xFFB300);
    case 8: return lv_color_hex(0xE53935);
    case 16: return lv_color_hex(0xD500F9);
    default: return lv_color_hex(0xCCCCCC);
    }
}

static void pages_scroll_cb(lv_event_t *e) {
    lv_obj_t *p = lv_event_get_target_obj(e);
    int32_t x = lv_obj_get_scroll_x(p);
    int page = (x + PAGE_W / 2) / PAGE_W;
    if (page < 0) page = 0;
    if (page >= NB_PAGES) page = NB_PAGES - 1;
    for (int i = 0; i < NB_PAGES; i++) {
        lv_obj_set_style_bg_color(dots[i], i == page ? lv_color_hex(0x00E5FF) : lv_color_hex(0x3A3A55), 0);
    }
}

static lv_obj_t *make_page(lv_obj_t *parent, int idx) {
    lv_obj_t *pg = lv_obj_create(parent);
    lv_obj_set_size(pg, PAGE_W, PAGE_H);
    lv_obj_set_pos(pg, idx * PAGE_W, 0);
    lv_obj_set_style_bg_color(pg, lv_color_hex(0x0B0B12), 0);
    lv_obj_set_style_border_width(pg, 0, 0);
    lv_obj_set_style_radius(pg, 0, 0);
    lv_obj_set_style_pad_all(pg, 0, 0);
    lv_obj_clear_flag(pg, LV_OBJ_FLAG_SCROLLABLE);
    return pg;
}

static void canvas_px(int x, int y, lv_color_t col) {
    if (x < 0 || y < 0 || x >= LIDAR_CANVAS_SIZE || y >= LIDAR_CANVAS_SIZE) return;
    lv_canvas_set_px(lidar_canvas, x, y, col, LV_OPA_COVER);
}

static void draw_lidar() {
    lv_canvas_fill_bg(lidar_canvas, lv_color_hex(0x101018), LV_OPA_COVER);
    int c = LIDAR_CANVAS_SIZE / 2;
    lv_color_t ring = lv_color_hex(0x3A3A55);
    for (int m = 1; m <= 3; m++) {
        int r = (int)(m * LIDAR_PX_PER_M);
        for (int deg = 0; deg < 360; deg++) {
            float a = deg * (float)M_PI / 180.0f;
            canvas_px(c + (int)(r * cosf(a)), c - (int)(r * sinf(a)), ring);
        }
    }
    for (int d = -140; d <= 140; d++) {
        canvas_px(c + d, c, ring);
        canvas_px(c, c + d, ring);
    }

    ScanData *s = &g_link.scan;
    float max_r = s->range_max > 0 ? s->range_max : 3.5f;
    float scale = 140.0f / max_r;
    lv_color_t pt = lv_color_hex(0x00E5FF);
    for (uint16_t i = 0; i < s->n; i++) {
        uint16_t r_mm = s->ranges[i];
        if (r_mm == SCAN_RANGE_INF) continue;
        float a = s->angle_min + i * s->angle_inc;
        float r = (r_mm / 1000.0f) * scale;
        if (r > 140.0f) r = 140.0f;
        int px = c + (int)(r * cosf(a));
        int py = c - (int)(r * sinf(a));
        canvas_px(px, py, pt);
        canvas_px(px + 1, py, pt);
        canvas_px(px, py + 1, pt);
        canvas_px(px + 1, py + 1, pt);
    }
    char info[64];
    snprintf(info, sizeof(info), "%u pts  |  portee max %.2f m", s->n, s->range_max);
    lv_label_set_text(lbl_lidar_info, info);
}

void ui_init() {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0B0B12), 0);

    lv_obj_t *bar = lv_obj_create(scr);
    lv_obj_set_size(bar, LCD_H_RES, 44);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x1C1C2E), 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(bar);
    lv_label_set_text(title, "TurtleBot3");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x00E5FF), 0);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 12, 0);

    lbl_link = lv_label_create(bar);
    lv_label_set_text(lbl_link, "HORS LIGNE");
    lv_obj_set_style_text_font(lbl_link, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_link, lv_color_hex(0xE53935), 0);
    lv_obj_align(lbl_link, LV_ALIGN_CENTER, 0, 0);

    lbl_top_batt = lv_label_create(bar);
    lv_label_set_text(lbl_top_batt, "BAT --");
    lv_obj_set_style_text_font(lbl_top_batt, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_top_batt, lv_color_hex(0xCCCCCC), 0);
    lv_obj_align(lbl_top_batt, LV_ALIGN_RIGHT_MID, -90, 0);

    lbl_top_esp = lv_label_create(bar);
    lv_label_set_text(lbl_top_esp, "ESP --");
    lv_obj_set_style_text_font(lbl_top_esp, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_top_esp, lv_color_hex(0x8A8A8A), 0);
    lv_obj_align(lbl_top_esp, LV_ALIGN_RIGHT_MID, -12, 0);

    pages = lv_obj_create(scr);
    lv_obj_set_size(pages, PAGE_W, PAGE_H);
    lv_obj_set_pos(pages, 0, 44);
    lv_obj_set_style_bg_color(pages, lv_color_hex(0x0B0B12), 0);
    lv_obj_set_style_border_width(pages, 0, 0);
    lv_obj_set_style_radius(pages, 0, 0);
    lv_obj_set_style_pad_all(pages, 0, 0);
    lv_obj_set_flex_flow(pages, LV_FLEX_FLOW_ROW);
    lv_obj_set_scroll_snap_x(pages, LV_SCROLL_SNAP_START);
    lv_obj_add_event_cb(pages, pages_scroll_cb, LV_EVENT_SCROLL, NULL);

    lv_obj_t *pg_batt = make_page(pages, 0);
    lv_obj_t *pg_lidar = make_page(pages, 1);
    lv_obj_t *pg_log = make_page(pages, 2);

    arc_batt = lv_arc_create(pg_batt);
    lv_obj_set_size(arc_batt, 220, 220);
    lv_arc_set_rotation(arc_batt, 135);
    lv_arc_set_bg_angles(arc_batt, 0, 270);
    lv_arc_set_range(arc_batt, 0, 100);
    lv_obj_align(arc_batt, LV_ALIGN_TOP_MID, 0, 16);
    lv_obj_set_style_arc_color(arc_batt, lv_color_hex(0x00E5FF), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc_batt, 12, LV_PART_INDICATOR);
    lv_obj_remove_style(arc_batt, NULL, LV_PART_KNOB);

    lbl_batt_v = lv_label_create(arc_batt);
    lv_label_set_text(lbl_batt_v, "--.-- V");
    lv_obj_set_style_text_font(lbl_batt_v, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lbl_batt_v, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(lbl_batt_v, LV_ALIGN_CENTER, 0, 0);

    lbl_batt_status = lv_label_create(pg_batt);
    lv_label_set_text(lbl_batt_status, "Robot hors ligne");
    lv_obj_set_style_text_color(lbl_batt_status, lv_color_hex(0xCCCCCC), 0);
    lv_obj_align(lbl_batt_status, LV_ALIGN_TOP_MID, 0, 250);

    lbl_batt_esp = lv_label_create(pg_batt);
    lv_label_set_text(lbl_batt_esp, "ESP32: --.-- V (--%)");
    lv_obj_set_style_text_color(lbl_batt_esp, lv_color_hex(0x8A8A8A), 0);
    lv_obj_align(lbl_batt_esp, LV_ALIGN_TOP_MID, 0, 280);

    lidar_canvas = lv_canvas_create(pg_lidar);
    lv_canvas_set_buffer(lidar_canvas, lidar_buf, LIDAR_CANVAS_SIZE, LIDAR_CANVAS_SIZE, LV_COLOR_FORMAT_RGB565);
    lv_obj_align(lidar_canvas, LV_ALIGN_TOP_MID, 0, 8);
    lbl_lidar_info = lv_label_create(pg_lidar);
    lv_label_set_text(lbl_lidar_info, "en attente du lidar...");
    lv_obj_set_style_text_color(lbl_lidar_info, lv_color_hex(0xCCCCCC), 0);
    lv_obj_align(lbl_lidar_info, LV_ALIGN_BOTTOM_MID, 0, -8);

    log_list = lv_list_create(pg_log);
    lv_obj_set_size(log_list, LCD_H_RES - 16, PAGE_H - 60);
    lv_obj_align(log_list, LV_ALIGN_TOP_MID, 0, 8);

    lv_obj_t *dot_bar = lv_obj_create(scr);
    lv_obj_set_size(dot_bar, 90, 16);
    lv_obj_align(dot_bar, LV_ALIGN_BOTTOM_MID, 0, -6);
    lv_obj_set_style_bg_color(dot_bar, lv_color_hex(0x0B0B12), 0);
    lv_obj_set_style_bg_opa(dot_bar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(dot_bar, 0, 0);
    lv_obj_clear_flag(dot_bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(dot_bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(dot_bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(dot_bar, 0, 0);
    for (int i = 0; i < NB_PAGES; i++) {
        dots[i] = lv_obj_create(dot_bar);
        lv_obj_set_size(dots[i], 12, 12);
        lv_obj_set_pos(dots[i], 6 + i * 28, 2);
        lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dots[i], i == 0 ? lv_color_hex(0x00E5FF) : lv_color_hex(0x3A3A55), 0);
        lv_obj_set_style_border_width(dots[i], 0, 0);
        lv_obj_clear_flag(dots[i], LV_OBJ_FLAG_SCROLLABLE);
    }
}

void ui_on_log(uint8_t level, const char *msg, uint16_t len) {
    char buf[LOG_MSG_MAX + 1];
    if (len > LOG_MSG_MAX) len = LOG_MSG_MAX;
    memcpy(buf, msg, len);
    buf[len] = '\0';
    lv_obj_t *btn = lv_list_add_button(log_list, NULL, buf);
    lv_obj_t *lbl = lv_obj_get_child(btn, 0);
    lv_obj_set_style_text_color(lbl, level_color(level), 0);
    while (lv_obj_get_child_count(log_list) > LOG_MAX_ENTRIES) {
        lv_obj_delete(lv_obj_get_child(log_list, 0));
    }
    lv_obj_scroll_to_view(btn, LV_ANIM_ON);
}

void ui_tick() {
    bool online = g_link.online && (millis() - g_link.last_msg_ms < LINK_TIMEOUT_MS);
    lv_label_set_text(lbl_link, online ? "EN LIGNE" : "HORS LIGNE");
    lv_obj_set_style_text_color(lbl_link, online ? lv_color_hex(0x4CAF50) : lv_color_hex(0xE53935), 0);

    char buf[48];
    if (g_link.batt_ms > 0) {
        snprintf(buf, sizeof(buf), "BAT %u%%", g_link.batt_percent);
        lv_obj_set_style_text_color(lbl_top_batt, g_link.batt_percent < 20 ? lv_color_hex(0xE53935) : lv_color_hex(0xCCCCCC), 0);
    } else {
        snprintf(buf, sizeof(buf), "BAT --");
    }
    lv_label_set_text(lbl_top_batt, buf);

    uint16_t mv = pmic_battery_mv();
    uint8_t pct = pmic_battery_percent();
    snprintf(buf, sizeof(buf), "ESP %.2fV", mv / 1000.0f);
    lv_label_set_text(lbl_top_esp, buf);

    if (g_link.batt_ms > 0) {
        lv_arc_set_value(arc_batt, g_link.batt_percent);
        snprintf(buf, sizeof(buf), "%.2f V", g_link.batt_voltage);
        lv_label_set_text(lbl_batt_v, buf);
        lv_obj_set_style_text_color(lbl_batt_v, g_link.batt_percent < 20 ? lv_color_hex(0xE53935) : lv_color_hex(0xFFFFFF), 0);
        snprintf(buf, sizeof(buf), "%s  |  %u %%", g_link.batt_charging ? "En charge" : "Decharge", g_link.batt_percent);
        lv_label_set_text(lbl_batt_status, buf);
    } else {
        lv_label_set_text(lbl_batt_v, "--.-- V");
        lv_label_set_text(lbl_batt_status, "Robot hors ligne");
    }
    snprintf(buf, sizeof(buf), "ESP32: %.2f V (%u%%)%s", mv / 1000.0f, pct, pmic_is_charging() ? "  charge" : "");
    lv_label_set_text(lbl_batt_esp, buf);

    if (g_link.scan_new) {
        g_link.scan_new = false;
        draw_lidar();
    }
}
