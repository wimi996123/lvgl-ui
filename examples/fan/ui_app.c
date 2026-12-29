#include "ui_app.h"
#include "ui/fan.h"

static unsigned rpm;

static unsigned ReadRpm(void *context)
{
    return *(unsigned *)context;
}

static void Toggle(void *context)
{
    unsigned *value = context;
    *value = *value ? 0 : 1800;
}

bool UiApp_Init(void)
{
    static const FanPort mock = { .context = &rpm, .read_rpm = ReadRpm, .toggle = Toggle };
    return Fan_Create(&mock);
}
