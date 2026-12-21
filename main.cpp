/* ============================================================================
 * main.cpp —— 程序入口、60 FPS 固定步长主循环与资源生命周期管理
 * 项目名称：大一 C 语言课程设计《伪 3D 跳一跳》
 * 开发环境：Visual Studio 2022 + EasyX（字符集请选择“使用多字节字符集”）
 * ============================================================================ */

#include "config.h"
#include "types.h"
#include "audio.h"
#include "block_list.h"
#include "physics.h"
#include "render.h"
#include "storage.h"
#include "ui.h"
#include <graphics.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

/* 获取高精度单调秒级时间戳 */
static double get_time_seconds(void) {
    static LARGE_INTEGER freq;
    LARGE_INTEGER counter;
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart / (double)freq.QuadPart;
}

/* 初始化全局游戏上下文（首次进入主菜单即展示 3D 场景背景） */
static void game_context_init(GameContext* ctx) {
    memset(ctx, 0, sizeof(GameContext));
    ctx->scene = SCENE_MENU;
    ctx->mode = MODE_NORMAL;
    ctx->theme = THEME_DAY;
    ctx->sound_enabled = 1;
    ctx->running = 1;
    ctx->rank_filter_mode = -1;

    block_list_init(&ctx->blocks);
    storage_rank_init(&ctx->ranks);

    /* 加载本地排行榜与检测是否存在有效存档 */
    storage_rank_load(&ctx->ranks);
    ctx->has_save_file = storage_save_exists();

    /* 生成一组初始 3D 方块用于主菜单背景展示 */
    block_list_setup_initial(ctx);
}

/* 退出前彻底释放全部堆内存，保证零内存泄漏 */
static void game_context_cleanup(GameContext* ctx) {
    block_list_clear(&ctx->blocks);
    storage_rank_clear(&ctx->ranks);
    audio_cleanup();
}

int main(void) {
    GameContext ctx;
    double last_time;
    ExMessage msg;

    srand((unsigned int)time(NULL));

    /* 1. 初始化图形窗口与双缓冲绘图 */
    initgraph(WIN_WIDTH, WIN_HEIGHT, 0);
    SetWindowText(GetHWnd(), "跳一跳 · 伪3D等轴测版（C语言课程设计）");
    BeginBatchDraw();

    /* 2. 初始化内存合成 WAV 音效与游戏上下文 */
    audio_init();
    game_context_init(&ctx);

    last_time = get_time_seconds();

    /* 3. 主事件与物理渲染循环（约 60 FPS） */
    while (ctx.running && IsWindow(GetHWnd())) {
        double now = get_time_seconds();
        double dt = now - last_time;
        double frame_end;
        int sleep_ms;

        last_time = now;
        /* 防止 InputBox 阻塞或拖拽窗口导致单帧 dt 突变 */
        if (dt > 0.05) dt = 0.05;
        if (dt < 0.0)  dt = 0.0;

        ctx.elapsed_time += dt;

        /* 3.1 非阻塞轮询并分发全部鼠标/键盘消息 */
        while (peekmessage(&msg, EX_MOUSE | EX_KEY)) {
            if (msg.message == WM_MOUSEMOVE) {
                ui_handle_mouse_move(&ctx, msg.x, msg.y);
            } else if (msg.message == WM_LBUTTONDOWN) {
                ui_handle_mouse_down(&ctx, msg.x, msg.y);
            } else if (msg.message == WM_LBUTTONUP) {
                ui_handle_mouse_up(&ctx, msg.x, msg.y);
            } else if (msg.message == WM_KEYDOWN) {
                ui_handle_key_down(&ctx, msg.vkcode);
            } else if (msg.message == WM_KEYUP) {
                ui_handle_key_up(&ctx, msg.vkcode);
            }
        }

        /* 3.2 按当前场景推进物理或特效 */
        if (ctx.scene == SCENE_PLAYING) {
            physics_update(&ctx, dt);
        } else {
            physics_update_effects(&ctx, dt);
        }

        /* 3.3 双缓冲整帧渲染并一次性提交屏幕 */
        render_frame(&ctx);
        FlushBatchDraw();

        /* 3.4 精准控帧降低 CPU 占用 */
        frame_end = get_time_seconds();
        sleep_ms = (int)((FIXED_DT - (frame_end - now)) * 1000.0);
        if (sleep_ms > 1) {
            Sleep((DWORD)sleep_ms);
        } else {
            Sleep(1);
        }
    }

    /* 4. 释放资源并关闭窗口 */
    EndBatchDraw();
    game_context_cleanup(&ctx);
    closegraph();
    return 0;
}
