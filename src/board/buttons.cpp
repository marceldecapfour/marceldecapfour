#include <Arduino.h>
#include "config.h"
#include "buttons.h"

static bool key_was_down = false;
static uint32_t key_down_ms = 0;
static bool long_fired = false;

void buttons_init() {
    pinMode(PIN_BTN_KEY, INPUT_PULLUP);
    pinMode(PIN_BTN_BOOT, INPUT_PULLUP);
}

ButtonEvent buttons_poll() {
    bool down = digitalRead(PIN_BTN_KEY) == LOW;
    uint32_t now = millis();
    if (down && !key_was_down) {
        key_down_ms = now;
        long_fired = false;
    } else if (down && !long_fired && now - key_down_ms >= KEY_LONG_PRESS_MS) {
        long_fired = true;
        key_was_down = down;
        return BTN_KEY_LONG;
    } else if (!down && key_was_down) {
        key_was_down = false;
        if (!long_fired && now - key_down_ms >= 50) {
            return BTN_KEY_SHORT;
        }
    }
    key_was_down = down;
    return BTN_NONE;
}
