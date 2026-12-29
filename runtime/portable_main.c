#include "vts.h"
#include "lvgl_port.h"
#include "ui_app.h"
#include <stdlib.h>

static uint32_t now(void *ctx) { return vts_now(ctx); }
static bool write_rect(void *ctx, int32_t x, int32_t y, uint32_t width, uint32_t height,
                       const uint8_t *pixels, bool last)
{
    (void)last;
    const uint16_t one = 1;
    VtsFormat format = *(const uint8_t *)&one ? VTS_RGB565_LE : VTS_RGB565_BE;
    return vts_write(ctx,x,y,width,height,format,pixels,(size_t)width*height*2,width*2);
}
static bool read_touch(void *ctx, LvglPortTouch_t *out)
{
    VtsTouch t = vts_touch(ctx);
    *out = (LvglPortTouch_t){t.x,t.y,t.pressed,false};
    return true;
}
static bool start(Vts *s, int w, int h, void *ctx)
{
    size_t bytes = (size_t)w*24*2;
    void **allocation = ctx;
    *allocation = malloc(bytes+63);
    if (!*allocation) return false;
    void *aligned = (void *)(((uintptr_t)*allocation+63) & ~(uintptr_t)63);
    LvglPortOps_t ops = {.pContext=s,.now_ms=now,.write_rect=write_rect,.read_touch=read_touch};
    return LvglPort_Init(&ops,w,h,aligned,bytes) && UiApp_Init();
}
static bool tick(Vts *s, void *ctx)
{
    (void)ctx;
#ifdef VTS_IMMEDIATE_INPUT
    static VtsTouch previous;
    VtsTouch t = vts_touch(s);
    if (t.pressed != previous.pressed || (t.pressed && (t.x != previous.x || t.y != previous.y)))
        LvglPort_ReadNow();
    previous = t;
#else
    (void)s;
#endif
    LvglPort_Run();
    return LvglPort_FlushErrors() == 0;
}
int main(int argc, char **argv)
{
    void *buffer = NULL;
    int rc = vts_run(argc,argv,start,tick,&buffer);
    free(buffer);
    return rc ? rc : (LvglPort_FlushCount() ? 0 : 1);
}
