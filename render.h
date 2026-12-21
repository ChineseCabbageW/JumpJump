#ifndef JUMP_RENDER_H
#define JUMP_RENDER_H

/* ============================================================================
 * render.h —— EasyX 双缓冲等轴测立体渲染模块
 * 职责：昼夜背景、画家算法立体方块、彩蛋纹样、棋子动画、辅助线轨迹、HUD 与各场景界面
 * ============================================================================ */

#include "types.h"

/* 渲染整帧画面（内部不调用 FlushBatchDraw，由主循环统一刷新防闪烁） */
void render_frame(const GameContext* ctx);

#endif /* JUMP_RENDER_H */
