/**
 * @file preview_main.c
 * @brief 用 VirtualTouchScreen C ABI 为共享 UI 提供 Windows 平台回调。
 */
#include <windows.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>

#include "lvgl_port.h"
#include "ui_app.h"
#include "vscreen.h"

/** 绘图缓冲及预览时序。 */
enum
{
    DRAW_ROWS = 24,
    DRAW_ALIGNMENT = 64,
    WAIT_FOR_HOST_MS = 10000,
    HOST_RETRY_MS = 100,
    IDLE_MAX_MS = 20,
};

static uint32_t Preview_NowMs(void *pContext)
{
    (void)pContext;
    return (uint32_t)GetTickCount64();
}

static bool Preview_WriteRect(void *pContext, int32_t x, int32_t y, uint32_t width,
                              uint32_t height, const uint8_t *pPixels, bool last)
{
    (void)pContext;
    const VScreenWriteRect_t request = {
        .struct_size = sizeof(request),
        .abi_version = VSCREEN_ABI_VERSION,
        .x = x,
        .y = y,
        .width = width,
        .height = height,
        .pixels = pPixels,
        .pixels_size_bytes = (uint64_t)width * height * sizeof(uint16_t),
        .stride_bytes = (uint64_t)width * sizeof(uint16_t),
        .pixel_format = VSCREEN_PIXEL_FORMAT_RGB565,
        .flags = last ? VSCREEN_WRITE_FLAG_FLUSH : VSCREEN_WRITE_FLAG_DEFER_PRESENT,
    };
    return VScreen_WriteRect(&request) == VSCREEN_OK;
}

static bool Preview_ReadTouch(void *pContext, LvglPortTouch_t *pTouch)
{
    (void)pContext;
    VScreenTouch_t sample = {
        .struct_size = sizeof(sample),
        .abi_version = VSCREEN_ABI_VERSION,
    };
    const int32_t status = VScreen_ReadTouch(VSCREEN_TOUCH_MODE_EVENT, &sample);
    if (status != VSCREEN_OK && status != VSCREEN_E_QUEUE_OVERFLOW)
    {
        return false;
    }
    pTouch->x = sample.x;
    pTouch->y = sample.y;
    pTouch->pressed = sample.pressed != 0;
    pTouch->has_more = sample.has_more != 0;
    return true;
}

static bool Preview_Connect(VScreenScreenInfo_t *pScreen)
{
    const uint32_t start_ms = Preview_NowMs(NULL);
    while (Preview_NowMs(NULL) - start_ms < WAIT_FOR_HOST_MS)
    {
        VScreenTouch_t sample = {
            .struct_size = sizeof(sample),
            .abi_version = VSCREEN_ABI_VERSION,
        };
        const int32_t status = VScreen_ReadTouch(VSCREEN_TOUCH_MODE_LATEST, &sample);
        if (status == VSCREEN_OK)
        {
            *pScreen = sample.screen;
            return true;
        }
        if (status != VSCREEN_E_NOT_CONNECTED && status != VSCREEN_E_NOT_READY)
        {
            fprintf(stderr, "VirtualTouchScreen: %s (%ld)\n", VScreen_StatusText(status), (long)status);
            return false;
        }
        Sleep(HOST_RETRY_MS);
    }
    fputs("VirtualTouchScreen host not ready. Create an RGB565 screen first.\n", stderr);
    return false;
}

/** 可传秒数供自动预览检查，省略时持续运行。 */
int main(int argc, char **argv)
{
    char *pEnd = NULL;
    const unsigned long seconds = argc == 2 ? strtoul(argv[1], &pEnd, 10) : 0;
    if (argc > 2 || (argc == 2 && (!seconds || seconds > 3600 || *pEnd)))
    {
        fputs("Usage: ui_preview [seconds]\n", stderr);
        return 2;
    }
    VScreenScreenInfo_t screen = {0};
    if (!Preview_Connect(&screen))
    {
        return 1;
    }
    if (screen.pixel_format != VSCREEN_PIXEL_FORMAT_RGB565 || !screen.width || !screen.height ||
        screen.width > UINT16_MAX || screen.height > UINT16_MAX)
    {
        fputs("An RGB565 screen with a valid size is required.\n", stderr);
        return 1;
    }
    const size_t draw_bytes = (size_t)screen.width * DRAW_ROWS * sizeof(uint16_t);
    void *pDrawBuffer = _aligned_malloc(draw_bytes, DRAW_ALIGNMENT);
    if (!pDrawBuffer)
    {
        return 1;
    }
    const LvglPortOps_t port = {
        .now_ms = Preview_NowMs,
        .write_rect = Preview_WriteRect,
        .read_touch = Preview_ReadTouch,
    };
    if (!LvglPort_Init(&port, (uint16_t)screen.width, (uint16_t)screen.height, pDrawBuffer, draw_bytes) ||
        !UiApp_Init())
    {
        fputs("LVGL initialization failed.\n", stderr);
        return 1;
    }

    const uint32_t start_ms = Preview_NowMs(NULL);
    while (!seconds || Preview_NowMs(NULL) - start_ms < seconds * 1000)
    {
        const uint32_t wait_ms = LvglPort_Run();
        Sleep(wait_ms > IDLE_MAX_MS ? IDLE_MAX_MS : (wait_ms ? wait_ms : 1));
    }
    printf("VirtualTouchScreen %lu x %lu RGB565: %lu rectangles, %lu errors\n",
           (unsigned long)screen.width, (unsigned long)screen.height,
           (unsigned long)LvglPort_FlushCount(), (unsigned long)LvglPort_FlushErrors());
    return LvglPort_FlushCount() && !LvglPort_FlushErrors() ? 0 : 1;
}
