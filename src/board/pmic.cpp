#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "pmic.h"

#define REG_STATUS1 0x00
#define REG_STATUS2 0x01
#define REG_LDO_ONOFF_CTRL0 0x90
#define REG_LDO_VOL2_CTRL 0x94
#define REG_BAT_ADC_H 0x34
#define REG_BAT_ADC_L 0x35
#define REG_BAT_PERCENT 0xA4

static bool i2c_write_reg(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(AXP2101_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

static bool i2c_read_regs(uint8_t reg, uint8_t *buf, uint8_t len) {
    Wire.beginTransmission(AXP2101_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    return Wire.requestFrom(AXP2101_ADDR, len) == len && Wire.readBytes(buf, len) == len;
}

static bool i2c_set_bit(uint8_t reg, uint8_t bit) {
    uint8_t v;
    if (!i2c_read_regs(reg, &v, 1)) return false;
    return i2c_write_reg(reg, v | (1 << bit));
}

static bool i2c_clr_bit(uint8_t reg, uint8_t bit) {
    uint8_t v;
    if (!i2c_read_regs(reg, &v, 1)) return false;
    return i2c_write_reg(reg, v & ~(1 << bit));
}

bool pmic_init() {
    uint8_t v;
    if (!i2c_read_regs(REG_LDO_VOL2_CTRL, &v, 1)) return false;
    uint8_t want = (3300 - 500) / 100;
    if ((v & 0x1F) != want) {
        if (!i2c_write_reg(REG_LDO_VOL2_CTRL, (v & 0xE0) | want)) return false;
    }
    return i2c_set_bit(REG_LDO_ONOFF_CTRL0, 2);
}

void pmic_panel_power(bool on) {
    if (on) i2c_set_bit(REG_LDO_ONOFF_CTRL0, 2);
    else i2c_clr_bit(REG_LDO_ONOFF_CTRL0, 2);
}

bool pmic_battery_present() {
    uint8_t v;
    if (!i2c_read_regs(REG_STATUS1, &v, 1)) return false;
    return (v & 0x08) != 0;
}

uint16_t pmic_battery_mv() {
    uint8_t d[2];
    if (!i2c_read_regs(REG_BAT_ADC_H, d, 2)) return 0;
    uint16_t raw = ((uint16_t)d[0] << 4) | (d[1] >> 4);
    return (uint16_t)(raw * 1.1f);
}

uint8_t pmic_battery_percent() {
    uint8_t v;
    if (!i2c_read_regs(REG_BAT_PERCENT, &v, 1)) return 0;
    return v & 0x7F;
}

bool pmic_is_charging() {
    uint8_t v;
    if (!i2c_read_regs(REG_STATUS2, &v, 1)) return false;
    uint8_t st = v & 0x07;
    return st >= 1 && st <= 3;
}
