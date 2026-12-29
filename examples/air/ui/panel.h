#pragma once
#include <stdbool.h>

typedef enum { ECO, AUTO, BOOST } AirMode;
typedef struct { AirMode mode; unsigned rpm, watts, flow; } AirStatus;
typedef struct {
    void *context;
    AirStatus (*read)(void *context);
    void (*select)(void *context, AirMode mode);
} AirPort;

/* One panel per process. Keep the port alive for the lifetime of the screen. */
bool Air_Create(const AirPort *port);
void Air_Refresh(void);
