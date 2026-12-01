#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "touch.h"

void touch_init() {
    pinMode(PIN_TOUCH_RST, OUTPUT);
    digitalWrite(PIN_TOUCH_RST, HIGH);
    delay(200);
    digitalWrite(PIN_TOUCH_RST, LOW);
    delay(200);
    digitalWrite(PIN_TOUCH_RST, HIGH);
    delay(200);
}

bool touch_read(uint16_t *x, uint16_t *y) {
    uint8_t reg[2] = {0xD0, 0x00};
    uint8_t data[10] = {0};
    Wire.beginTransmission(TOUCH_CST9220_ADDR);
    Wire.write(reg, 2);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(TOUCH_CST9220_ADDR, 10) != 10) return false;
    Wire.readBytes(data, 10);
    if (data[6] != 0xAB) return false;
    uint8_t points = data[5] & 0x7F;
    if (points == 0) return false;
    uint8_t status = data[0] & 0x0F;
    if (status != 0x06) return false;
    *y = ((uint16_t)data[1] << 4) | (data[3] >> 4);
    *x = LCD_H_RES - (((uint16_t)data[2] << 4) | (data[3] & 0x0F));
    if (*x > LCD_H_RES) *x = LCD_H_RES;
    if (*y > LCD_V_RES) *y = LCD_V_RES;
    return true;
}
