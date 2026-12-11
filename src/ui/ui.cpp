#include <Arduino.h>
#include <WiFi.h>
#include <lvgl.h>
#include <string.h>
#include "config.h"
#include "protocol.h"
#include "board/battery.h"
#include "ui.h"

#define LINK_TIMEOUT_MS 3000
#define BAR_H 30
#define DOT_H 16
#define PAGE_W LCD_H_RES
#define PAGE_H (LCD_V_RES - BAR_H - DOT_H)
#define NB_PAGES 3

#define COL_BG LV_COLOR_MAKE(0xFF, 0xFF, 0xFF)
#define COL_FG LV_COLOR_MAKE(0x00, 0x00, 0x00)

static lv_obj_t *lbl_link;
static lv_obj_t *lbl_top_batt;
static lv_obj_t *pages;
static lv_obj_t *dots[NB_PAGES];
static lv_obj_t *arc_batt;
static lv_obj_t *lbl_batt_v;
static lv_obj_t *lbl_batt_status;
static lv_obj_t *lbl_batt_esp;
static lv_obj_t *lbl_wifi_ssid;
static lv_obj_t *lbl_wifi_ip;
static lv_obj_t *lbl_wifi_rssi;
static lv_obj_t *lbl_wifi_robot;
static lv_obj_t *lbl_wifi_state;
static lv_obj_t *log_list;

static void pages_scroll_cb(lv_event_t *e) {
    lv_obj_t *p = lv_event_get_target_obj(e);
    int32_t x = lv_obj_get_scroll_x(p);
    int page = (x + PAGE_W / 2) / PAGE_W;
    if (page < 0) page = 0;
    if (page >= NB_PAGES) page = NB_PAGES - 1;
    for (int i = 0; i < NB_PAGES; i++) {
        lv_obj_set_style_bg_color(dots[i], i == page ? COL_FG : COL_BG, 0);
        lv_obj_set_style_border_width(dots[i], i == page ? 0 : 1, 0);
        lv_obj_set_style_border_color(dots[i], COL_FG, 0);
    }
}

static lv_obj_t *make_page(lv_obj_t *parent, int idx) {
    lv_obj_t *pg = lv_obj_create(parent);
    lv_obj_set_size(pg, PAGE_W, PAGE_H);
    lv_obj_set_pos(pg, idx * PAGE_W, 0);
    lv_obj_set_style_bg_color(pg, COL_BG, 0);
    lv_obj_set_style_border_width(pg, 0, 0);
    lv_obj_set_style_radius(pg, 0, 0);
    lv_obj_set_style_pad_all(pg, 0, 0);
    lv_obj_clear_flag(pg, LV_OBJ_FLAG_SCROLLABLE);
    return pg;
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *txt, lv_align_t align, int32_t y_off) {
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, txt);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl, COL_FG, 0);
    lv_obj_align(lbl, align, 0, y_off);
    return lbl;
}

void ui_init() {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, COL_BG, 0);

    lv_obj_t *bar = lv_obj_create(scr);
    lv_obj_set_size(bar, LCD_H_RES, BAR_H);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_style_bg_color(bar, COL_FG, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(bar);
    lv_label_set_text(title, "TurtleBot3");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(title, COL_BG, 0);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 8, 0);

    lbl_link = lv_label_create(bar);
    lv_label_set_text(lbl_link, "HORS LIGNE");
    lv_obj_set_style_text_font(lbl_link, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_link, COL_BG, 0);
    lv_obj_align(lbl_link, LV_ALIGN_CENTER, 0, 0);

    lbl_top_batt = lv_label_create(bar);
    lv_label_set_text(lbl_top_batt, "BAT --");
    lv_obj_set_style_text_font(lbl_top_batt, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_top_batt, COL_BG, 0);
    lv_obj_align(lbl_top_batt, LV_ALIGN_RIGHT_MID, -8, 0);

    pages = lv_obj_create(scr);
    lv_obj_set_size(pages, PAGE_W, PAGE_H);
    lv_obj_set_pos(pages, 0, BAR_H);
    lv_obj_set_style_bg_color(pages, COL_BG, 0);
    lv_obj_set_style_border_width(pages, 0, 0);
    lv_obj_set_style_radius(pages, 0, 0);
    lv_obj_set_style_pad_all(pages, 0, 0);
    lv_obj_set_flex_flow(pages, LV_FLEX_FLOW_ROW);
    lv_obj_set_scroll_snap_x(pages, LV_SCROLL_SNAP_START);
    lv_obj_add_event_cb(pages, pages_scroll_cb, LV_EVENT_SCROLL, NULL);

    lv_obj_t *pg_batt = make_page(pages, 0);
    lv_obj_t *pg_wifi = make_page(pages, 1);
    lv_obj_t *pg_log = make_page(pages, 2);

    arc_batt = lv_arc_create(pg_batt);
    lv_obj_set_size(arc_batt, 180, 180);
    lv_arc_set_rotation(arc_batt, 135);
    lv_arc_set_bg_angles(arc_batt, 0, 270);
    lv_arc_set_range(arc_batt, 0, 100);
    lv_obj_align(arc_batt, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_set_style_arc_color(arc_batt, COL_FG, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc_batt, 10, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_batt, lv_color_hex(0x888888), LV_PART_MAIN);
    lv_obj_remove_style(arc_batt, NULL, LV_PART_KNOB);

    lbl_batt_v = lv_label_create(arc_batt);
    lv_label_set_text(lbl_batt_v, "--.-- V");
    lv_obj_set_style_text_font(lbl_batt_v, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lbl_batt_v, COL_FG, 0);
    lv_obj_align(lbl_batt_v, LV_ALIGN_CENTER, 0, 0);

    lbl_batt_status = make_label(pg_batt, "Robot hors ligne", LV_ALIGN_TOP_MID, 196);
    lbl_batt_esp = make_label(pg_batt, "Batt. ESP32: --.-- V (--%)", LV_ALIGN_TOP_MID, 224);

    lbl_wifi_ssid = make_label(pg_wifi, "SSID: --", LV_ALIGN_TOP_MID, 8);
    lbl_wifi_ip = make_label(pg_wifi, "IP: --", LV_ALIGN_TOP_MID, 36);
    lbl_wifi_rssi = make_label(pg_wifi, "RSSI: -- dBm", LV_ALIGN_TOP_MID, 64);
    lbl_wifi_robot = make_label(pg_wifi, "Robot: --", LV_ALIGN_TOP_MID, 92);
    lbl_wifi_state = make_label(pg_wifi, "Lien: --", LV_ALIGN_TOP_MID, 120);
    make_label(pg_wifi, "KEY: page suivante / appui long: voix", LV_ALIGN_BOTTOM_MID, -8);

    log_list = lv_list_create(pg_log);
    lv_obj_set_size(log_list, LCD_H_RES - 16, PAGE_H - 16);
    lv_obj_align(log_list, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_set_style_bg_color(log_list, COL_BG, 0);
    lv_obj_set_style_border_width(log_list, 1, 0);
    lv_obj_set_style_border_color(log_list, COL_FG, 0);
    lv_obj_set_style_text_color(log_list, COL_FG, 0);

    lv_obj_t *dot_bar = lv_obj_create(scr);
    lv_obj_set_size(dot_bar, 90, DOT_H);
    lv_obj_align(dot_bar, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_set_style_bg_color(dot_bar, COL_BG, 0);
    lv_obj_set_style_bg_opa(dot_bar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(dot_bar, 0, 0);
    lv_obj_clear_flag(dot_bar, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < NB_PAGES; i++) {
        dots[i] = lv_obj_create(dot_bar);
        lv_obj_set_size(dots[i], 12, 12);
        lv_obj_set_pos(dots[i], 6 + i * 28, 2);
        lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dots[i], i == 0 ? COL_FG : COL_BG, 0);
        lv_obj_set_style_border_width(dots[i], i == 0 ? 0 : 1, 0);
        lv_obj_set_style_border_color(dots[i], COL_FG, 0);
        lv_obj_clear_flag(dots[i], LV_OBJ_FLAG_SCROLLABLE);
    }
}

void ui_next_page() {
    int32_t x = lv_obj_get_scroll_x(pages);
    int page = (x + PAGE_W / 2) / PAGE_W;
    int next = (page + 1) % NB_PAGES;
    lv_obj_scroll_to_x(pages, next * PAGE_W, LV_ANIM_ON);
}

void ui_on_log(uint8_t level, const char *msg, uint16_t len) {
    char buf[LOG_MSG_MAX + 1];
    if (len > LOG_MSG_MAX) len = LOG_MSG_MAX;
    memcpy(buf, msg, len);
    buf[len] = '\0';
    lv_obj_t *btn = lv_list_add_button(log_list, NULL, buf);
    lv_obj_t *lbl = lv_obj_get_child(btn, 0);
    lv_obj_set_style_text_color(lbl, COL_FG, 0);
    if (level >= 8) {
        lv_obj_set_style_bg_color(btn, COL_FG, 0);
        lv_obj_set_style_text_color(lbl, COL_BG, 0);
    }
    while (lv_obj_get_child_count(log_list) > LOG_MAX_ENTRIES) {
        lv_obj_delete(lv_obj_get_child(log_list, 0));
    }
    lv_obj_scroll_to_view(btn, LV_ANIM_ON);
}

void ui_tick() {
    bool online = g_link.online && (millis() - g_link.last_msg_ms < LINK_TIMEOUT_MS);
    lv_label_set_text(lbl_link, online ? "EN LIGNE" : "HORS LIGNE");

    char buf[64];
    if (g_link.batt_ms > 0) {
        snprintf(buf, sizeof(buf), "BAT %u%%", g_link.batt_percent);
    } else {
        snprintf(buf, sizeof(buf), "BAT --");
    }
    lv_label_set_text(lbl_top_batt, buf);

    if (g_link.batt_ms > 0) {
        lv_arc_set_value(arc_batt, g_link.batt_percent);
        snprintf(buf, sizeof(buf), "%.2f V", g_link.batt_voltage);
        lv_label_set_text(lbl_batt_v, buf);
        snprintf(buf, sizeof(buf), "%s | %u %%", g_link.batt_charging ? "En charge" : "Decharge", g_link.batt_percent);
        lv_label_set_text(lbl_batt_status, buf);
    } else {
        lv_label_set_text(lbl_batt_v, "--.-- V");
        lv_label_set_text(lbl_batt_status, "Robot hors ligne");
    }
    uint16_t mv = battery_mv();
    uint8_t pct = battery_percent();
    snprintf(buf, sizeof(buf), "Batt. ESP32: %.2f V (%u%%)", mv / 1000.0f, pct);
    lv_label_set_text(lbl_batt_esp, buf);

    if (WiFi.status() == WL_CONNECTED) {
        snprintf(buf, sizeof(buf), "SSID: %s", WiFi.SSID().c_str());
        lv_label_set_text(lbl_wifi_ssid, buf);
        snprintf(buf, sizeof(buf), "IP: %s", WiFi.localIP().toString().c_str());
        lv_label_set_text(lbl_wifi_ip, buf);
        snprintf(buf, sizeof(buf), "RSSI: %d dBm", WiFi.RSSI());
        lv_label_set_text(lbl_wifi_rssi, buf);
    } else {
        lv_label_set_text(lbl_wifi_ssid, "SSID: connexion...");
        lv_label_set_text(lbl_wifi_ip, "IP: --");
        lv_label_set_text(lbl_wifi_rssi, "RSSI: --");
    }
    snprintf(buf, sizeof(buf), "Robot: %s:%d", ROBOT_HOST, ROBOT_TCP_PORT);
    lv_label_set_text(lbl_wifi_robot, buf);
    uint32_t age = g_link.last_msg_ms ? (millis() - g_link.last_msg_ms) / 1000 : 0;
    snprintf(buf, sizeof(buf), "Lien: %s (%lus)", online ? "OK" : "HS", (unsigned long)age);
    lv_label_set_text(lbl_wifi_state, buf);
}
