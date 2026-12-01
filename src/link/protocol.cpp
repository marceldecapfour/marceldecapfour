#include <Arduino.h>
#include <string.h>
#include "config.h"
#include "protocol.h"

LinkState g_link = {};

static log_cb_t s_log_cb = nullptr;
static uint8_t frame[1 + 2 + 4 + 8 + 360 * 2 + 1];
static size_t frame_len = 0;
static bool in_frame = false;
static bool escaped = false;

uint8_t protocol_crc8(const uint8_t *data, size_t len) {
    uint8_t crc = 0;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x80) ? (crc << 1) ^ 0x07 : (crc << 1);
        }
    }
    return crc;
}

void protocol_init(log_cb_t cb) {
    s_log_cb = cb;
    memset(&g_link, 0, sizeof(g_link));
}

static void handle_frame(const uint8_t *f, size_t len) {
    if (len < 5) return;
    uint8_t type = f[0];
    uint16_t dlen = f[1] | (f[2] << 8);
    if ((size_t)(3 + dlen + 1) != len) return;
    if (protocol_crc8(f, 3 + dlen) != f[3 + dlen]) return;
    const uint8_t *d = f + 3;
    g_link.last_msg_ms = millis();
    g_link.online = true;

    switch (type) {
    case MSG_BATT:
        if (dlen >= 6) {
            float v;
            memcpy(&v, d, 4);
            g_link.batt_voltage = v;
            g_link.batt_percent = d[4];
            g_link.batt_charging = d[5] != 0;
            g_link.batt_ms = millis();
        }
        break;
    case MSG_SCAN: {
        if (dlen < 18) break;
        uint16_t n;
        memcpy(&n, d, 2);
        if (n > LIDAR_MAX_POINTS || (size_t)(18 + n * 2) != dlen) break;
        g_link.scan.n = n;
        memcpy(&g_link.scan.angle_min, d + 2, 4);
        memcpy(&g_link.scan.angle_inc, d + 6, 4);
        memcpy(&g_link.scan.range_min, d + 10, 4);
        memcpy(&g_link.scan.range_max, d + 14, 4);
        memcpy(g_link.scan.ranges, d + 18, n * 2);
        g_link.scan_new = true;
        g_link.scan_ms = millis();
        break;
    }
    case MSG_LOG:
        if (dlen >= 3 && s_log_cb) {
            uint16_t mlen = d[1] | (d[2] << 8);
            if ((size_t)(3 + mlen) == dlen && mlen > 0) {
                s_log_cb(d[0], (const char *)(d + 3), mlen);
            }
        }
        break;
    case MSG_HB:
        break;
    default:
        break;
    }
}

void protocol_feed(uint8_t b) {
    if (b == SLIP_END) {
        if (in_frame && frame_len > 0) {
            handle_frame(frame, frame_len);
        }
        in_frame = true;
        frame_len = 0;
        escaped = false;
        return;
    }
    if (!in_frame) return;
    if (escaped) {
        if (b == SLIP_ESC_END) b = SLIP_END;
        else if (b == SLIP_ESC_ESC) b = SLIP_ESC;
        escaped = false;
    } else if (b == SLIP_ESC) {
        escaped = true;
        return;
    }
    if (frame_len < sizeof(frame)) {
        frame[frame_len++] = b;
    } else {
        in_frame = false;
        frame_len = 0;
    }
}
