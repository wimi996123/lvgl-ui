/**
 * @file lvgl_port.c
 * @brief 通过注入的时钟、显示与触摸回调移植 LVGL。
 */
#include "lvgl_port.h"
#include "lvgl.h"

/** 单显示器端口状态，仅在 LVGL 线程中读写。 */
static LvglPortOps_t s_ops = {0};
static uint32_t s_flush_errors = 0;
static uint32_t s_flush_count = 0;
#ifdef VTS_IMMEDIATE_INPUT
static lv_indev_t *s_pointer;
/* A press and release may both arrive between two LVGL polling ticks. */
void LvglPort_ReadNow(void)
{
    if (s_pointer) lv_indev_read(s_pointer);
}
#endif

static uint32_t LvglPort_Tick(void)
{
    return s_ops.now_ms(s_ops.pContext);
}

static void LvglPort_Flush(lv_display_t *pDisplay, const lv_area_t *pArea, uint8_t *pPixels)
{
    const uint32_t width = (uint32_t)lv_area_get_width(pArea);
    const uint32_t height = (uint32_t)lv_area_get_height(pArea);
    if (s_ops.write_rect(s_ops.pContext, pArea->x1, pArea->y1, width, height,
                         pPixels, lv_display_flush_is_last(pDisplay)))
    {
        ++s_flush_count;
    }
    else
    {
        ++s_flush_errors;
    }
    lv_display_flush_ready(pDisplay);
}

/** 变化区域均已绘入后台帧后，一次性交给 LCD。 */
static void LvglPort_SubmitFrame(lv_display_t *pDisplay, const lv_area_t *pArea, uint8_t *pPixels)
{
    (void)pArea;
    if (!lv_display_flush_is_last(pDisplay))
    {
        lv_display_flush_ready(pDisplay);
        return;
    }
    const uint32_t width = (uint32_t)lv_display_get_horizontal_resolution(pDisplay);
    const uint32_t height = (uint32_t)lv_display_get_vertical_resolution(pDisplay);
    if (s_ops.write_rect(s_ops.pContext, 0, 0, width, height, pPixels, true))
    {
        ++s_flush_count;
    }
    else
    {
        ++s_flush_errors;
        lv_display_flush_ready(pDisplay);
    }
}

/** 在 LVGL 要复用旧缓冲时等待平台交接，中断侧无需调用 LVGL。 */
static void LvglPort_WaitFrame(lv_display_t *pDisplay)
{
    s_ops.wait_frame(s_ops.pContext);
    lv_display_flush_ready(pDisplay);
}

static void LvglPort_ReadTouch(lv_indev_t *pInput, lv_indev_data_t *pData)
{
    (void)pInput;
    LvglPortTouch_t touch = {0};
    if (s_ops.read_touch(s_ops.pContext, &touch))
    {
        pData->point.x = touch.x;
        pData->point.y = touch.y;
        pData->state = touch.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        pData->continue_reading = touch.has_more;
    }
    else
    {
        pData->state = LV_INDEV_STATE_RELEASED;
    }
}

static bool LvglPort_InitBuffers(const LvglPortOps_t *pOps, uint16_t width, uint16_t height,
                                void *pDrawBuffer, void *pSecondBuffer, size_t drawBytes)
{
    if (!pOps || !pOps->now_ms || !pOps->write_rect || !pDrawBuffer ||
        !width || !height || drawBytes < (size_t)width * sizeof(uint16_t) ||
        drawBytes > UINT32_MAX)
    {
        return false;
    }
    const bool double_frame = pSecondBuffer != NULL;
    if (double_frame && (!pOps->wait_frame || pSecondBuffer == pDrawBuffer ||
                         drawBytes / sizeof(uint16_t) / width < height))
    {
        return false;
    }

    s_ops = *pOps;
    lv_init();
    lv_tick_set_cb(LvglPort_Tick);
    lv_display_t *pDisplay = lv_display_create(width, height);
    if (!pDisplay)
    {
        return false;
    }
    lv_display_set_color_format(pDisplay, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(pDisplay, pDrawBuffer, pSecondBuffer, (uint32_t)drawBytes,
                           double_frame ? LV_DISPLAY_RENDER_MODE_DIRECT : LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(pDisplay, double_frame ? LvglPort_SubmitFrame : LvglPort_Flush);
    if (double_frame)
    {
        lv_display_set_flush_wait_cb(pDisplay, LvglPort_WaitFrame);
    }

    if (pOps->read_touch)
    {
        lv_indev_t *pInput = lv_indev_create();
        if (!pInput)
        {
            return false;
        }
        lv_indev_set_type(pInput, LV_INDEV_TYPE_POINTER);
        lv_indev_set_display(pInput, pDisplay);
        lv_indev_set_read_cb(pInput, LvglPort_ReadTouch);
#ifdef VTS_IMMEDIATE_INPUT
        s_pointer = pInput;
#endif
    }
    return true;
}

bool LvglPort_Init(const LvglPortOps_t *pOps, uint16_t width, uint16_t height,
                   void *pDrawBuffer, size_t drawBytes)
{
    return LvglPort_InitBuffers(pOps, width, height, pDrawBuffer, NULL, drawBytes);
}

bool LvglPort_InitDouble(const LvglPortOps_t *pOps, uint16_t width, uint16_t height,
                         void *pBackBuffer, void *pFrontBuffer, size_t frameBytes)
{
    return pFrontBuffer && LvglPort_InitBuffers(pOps, width, height, pBackBuffer, pFrontBuffer, frameBytes);
}

uint32_t LvglPort_Run(void)
{
    return lv_timer_handler();
}

uint32_t LvglPort_FlushErrors(void)
{
    return s_flush_errors;
}

uint32_t LvglPort_FlushCount(void)
{
    return s_flush_count;
}
