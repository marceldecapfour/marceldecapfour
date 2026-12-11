#ifndef UI_H
#define UI_H

#include <stdint.h>

void ui_init();
void ui_on_log(uint8_t level, const char *msg, uint16_t len);
void ui_next_page();
void ui_tick();

#endif
