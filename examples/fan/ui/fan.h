#pragma once
#include <stdbool.h>

typedef struct {
    void *context;
    unsigned (*read_rpm)(void *context);
    void (*toggle)(void *context);
} FanPort;

/* Call once on the LVGL thread. Keep port and context alive with the screen. */
bool Fan_Create(const FanPort *port);
void Fan_Refresh(void);
