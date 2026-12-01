#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include <stddef.h>

#define SLIP_END 0xC0
#define SLIP_ESC 0xDB
#define SLIP_ESC_END 0xDC
#define SLIP_ESC_ESC 0xDD

#define MSG_BATT 0x01
#define MSG_SCAN 0x02
#define MSG_LOG 0x03
#define MSG_HB 0x04

#define SCAN_RANGE_INF 0xFFFF
#define LOG_MSG_MAX 160

struct ScanData {
    uint16_t n;
    float angle_min;
    float angle_inc;
    float range_min;
    float range_max;
    uint16_t ranges[360];
};

struct LinkState {
    bool online;
    uint32_t last_msg_ms;
    float batt_voltage;
    uint8_t batt_percent;
    bool batt_charging;
    uint32_t batt_ms;
    ScanData scan;
    bool scan_new;
    uint32_t scan_ms;
};

extern LinkState g_link;

typedef void (*log_cb_t)(uint8_t level, const char *msg, uint16_t len);

void protocol_init(log_cb_t cb);
void protocol_feed(uint8_t b);
uint8_t protocol_crc8(const uint8_t *data, size_t len);

#endif
