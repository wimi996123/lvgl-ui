#include "ui_app.h"
#include "ui/panel.h"

static AirStatus read_status(void *context)
{
    static const AirStatus preset[] = {
        { ECO, 1200, 18, 140 }, { AUTO, 2400, 36, 280 }, { BOOST, 3600, 72, 420 }
    };
    return preset[*(AirMode *)context];
}
static void select_mode(void *context, AirMode mode) { *(AirMode *)context = mode; }

bool UiApp_Init(void)
{
    static AirMode mode = AUTO;
    static const AirPort mock = { &mode, read_status, select_mode };
    return Air_Create(&mock);
}
