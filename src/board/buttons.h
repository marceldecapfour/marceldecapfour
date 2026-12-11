#ifndef BUTTONS_H
#define BUTTONS_H

enum ButtonEvent {
    BTN_NONE = 0,
    BTN_KEY_SHORT,
    BTN_KEY_LONG
};

void buttons_init();
ButtonEvent buttons_poll();

#endif
