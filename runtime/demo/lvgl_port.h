/**
 * @file    lvgl_port.h
 * @brief   在同一线程内驱动 LVGL 的平台接口。
 * @author  Codex
 * @date    2026-11-29
 * @version 1.0
 * @details 通过函数指针连接物理屏和虚拟屏。
 */
#ifndef LVGL_PORT_H
#define LVGL_PORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** 单点触摸的逻辑坐标与按下状态。 */
typedef struct
{
    int32_t x;
    int32_t y;
    bool pressed;
    bool has_more;
} LvglPortTouch_t;

/** RGB565 与输入接口。局部模式的 write_rect 返回前须完成复制。 */
typedef struct
{
    void *pContext;
    uint32_t (*now_ms)(void *pContext);
    bool (*write_rect)(void *pContext, int32_t x, int32_t y,
                       uint32_t width, uint32_t height, const uint8_t *pPixels, bool last);
    bool (*read_touch)(void *pContext, LvglPortTouch_t *pTouch);
    /** 双全屏模式必填。等待 LCD 交还旧缓冲，成功返回后 LVGL 才能重用它。 */
    void (*wait_frame)(void *pContext);
} LvglPortOps_t;

/**
 * @brief  初始化单显示器 LVGL。
 * @param  pOps 平台函数表，模块复制该表，不接管 pContext。
 * @param  width 屏幕逻辑宽度，单位为像素。
 * @param  height 屏幕逻辑高度，单位为像素。
 * @param  pDrawBuffer 对齐的 RGB565 绘图缓存，由调用方持有。
 * @param  drawBytes 绘图缓存的字节数，至少能容纳一行。
 * @return 初始化成功时返回 true。
 * @note 所有回调均在 LVGL 线程执行。read_touch 可为 NULL。
 */
bool LvglPort_Init(const LvglPortOps_t *pOps, uint16_t width, uint16_t height,
                   void *pDrawBuffer, size_t drawBytes);

/**
 * @brief 初始化两块共用全屏帧缓冲，write_rect 每帧只提交一次整屏。
 * @param pOps 平台回调，须提供 wait_frame。
 * @param width 屏幕宽度（像素）。
 * @param height 屏幕高度（像素）。
 * @param pBackBuffer 初始未被 LCD 扫描的 RGB565 全屏缓冲。
 * @param pFrontBuffer LCD 初始扫描的 RGB565 全屏缓冲。
 * @param frameBytes 每块全屏缓冲的字节数。
 * @return 初始化成功时返回 true。
 */
bool LvglPort_InitDouble(const LvglPortOps_t *pOps, uint16_t width, uint16_t height,
                         void *pBackBuffer, void *pFrontBuffer, size_t frameBytes);

/** 执行一次 LVGL 调度并返回建议的等待毫秒数。 */
uint32_t LvglPort_Run(void);
#ifdef VTS_IMMEDIATE_INPUT
void LvglPort_ReadNow(void);
#endif

/** 返回累计的显示写入失败次数。 */
uint32_t LvglPort_FlushErrors(void);

/** 返回累计的成功写入次数。 */
uint32_t LvglPort_FlushCount(void);

#endif
