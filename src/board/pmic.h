#ifndef PMIC_H
#define PMIC_H

#include <stdint.h>

bool pmic_init();
void pmic_panel_power(bool on);
uint16_t pmic_battery_mv();
uint8_t pmic_battery_percent();
bool pmic_is_charging();
bool pmic_battery_present();

#endif
