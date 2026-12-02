#include <Arduino.h>
#include "config.h"
#include "battery.h"

#define BAT_DIVIDER_RATIO 3.0f
#define BAT_FULL_MV 4120
#define BAT_EMPTY_MV 3000

void battery_init() {
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);
    pinMode(PIN_BAT_ADC, INPUT);
}

uint16_t battery_mv() {
    uint32_t acc = 0;
    for (int i = 0; i < 8; i++) {
        acc += analogRead(PIN_BAT_ADC);
        delay(1);
    }
    float mv = (acc / 8.0f) * (3300.0f / 4095.0f) * BAT_DIVIDER_RATIO;
    return (uint16_t)mv;
}

uint8_t battery_percent() {
    uint16_t mv = battery_mv();
    if (mv <= BAT_EMPTY_MV) return 0;
    if (mv >= BAT_FULL_MV) return 100;
    return (uint8_t)((mv - BAT_EMPTY_MV) * 100 / (BAT_FULL_MV - BAT_EMPTY_MV));
}
