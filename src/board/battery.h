#ifndef BATTERY_H
#define BATTERY_H

#include <stdint.h>

void battery_init();
uint16_t battery_mv();
uint8_t battery_percent();

#endif
