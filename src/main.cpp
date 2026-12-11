#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <lvgl.h>
#include "config.h"
#include "protocol.h"
#include "board/battery.h"
#include "board/buttons.h"
#include "board/display.h"
#include "board/sdcard.h"
#include "board/audio.h"
#include "voice.h"
#include "ui/ui.h"

static WiFiClient client;
static uint32_t last_reconnect_ms = 0;
static bool wifi_started = false;

static void link_on_log(uint8_t level, const char *msg, uint16_t len) {
    ui_on_log(level, msg, len);
}

static void link_service() {
    uint32_t now = millis();
    if (!wifi_started) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(WIFI_SSID, WIFI_PASS);
        wifi_started = true;
        last_reconnect_ms = now;
        return;
    }
    if (WiFi.status() != WL_CONNECTED) {
        if (now - last_reconnect_ms > WIFI_CONNECT_TIMEOUT_MS) {
            WiFi.disconnect();
            WiFi.begin(WIFI_SSID, WIFI_PASS);
            last_reconnect_ms = now;
        }
        g_link.online = false;
        return;
    }
    if (!client.connected()) {
        g_link.online = false;
        if (now - last_reconnect_ms >= TCP_RECONNECT_MS) {
            last_reconnect_ms = now;
            client.stop();
            client.connect(ROBOT_HOST, ROBOT_TCP_PORT);
        }
        return;
    }
    while (client.available()) {
        protocol_feed((uint8_t)client.read());
    }
}

static lv_timer_t *ui_timer;

static void ui_timer_cb(lv_timer_t *t) {
    ui_tick();
}

void setup() {
    Serial.begin(115200);
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);

    battery_init();
    buttons_init();
    display_init();
    protocol_init(link_on_log);
    ui_init();
    ui_timer = lv_timer_create(ui_timer_cb, 100, NULL);

    bool sd = sd_init();
    bool audio = sd && audio_init();
    if (audio) {
        audio_set_volume(VOICE_VOLUME_PCT);
        voice_init();
    }

    Serial.printf("SD ok=%d  audio ok=%d  WiFi SSID=%s  robot=%s:%d\n", sd, audio, WIFI_SSID, ROBOT_HOST, ROBOT_TCP_PORT);
}

void loop() {
    link_service();
    voice_service();
    switch (buttons_poll()) {
    case BTN_KEY_SHORT:
        ui_next_page();
        break;
    case BTN_KEY_LONG:
        voice_cmd_next();
        break;
    default:
        break;
    }
    lv_timer_handler();
    delay(5);
}
