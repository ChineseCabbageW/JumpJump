#ifndef JUMP_UI_H
#define JUMP_UI_H

/* ============================================================================
 * ui.h —— 界面按钮布局（单一数据源）与鼠标/键盘事件分发模块
 * 说明：render.cpp 与 ui.cpp 共用下方 UiRect 坐标函数，保证绘制与点击热区 100% 同步
 * ============================================================================ */

#include "types.h"

/* HUD 右上角快捷按钮热区 */
UiRect ui_rect_hud_assist(void);
UiRect ui_rect_hud_theme(void);
UiRect ui_rect_hud_sound(void);
UiRect ui_rect_hud_pause(void);

/* 主菜单按钮热区 */
UiRect ui_rect_menu_mode(int idx);
UiRect ui_rect_menu_start(void);
UiRect ui_rect_menu_continue(void);
UiRect ui_rect_menu_rank(void);
UiRect ui_rect_menu_help(void);
UiRect ui_rect_menu_exit(void);

/* 暂停界面按钮热区 */
UiRect ui_rect_pause_resume(void);
UiRect ui_rect_pause_restart(void);
UiRect ui_rect_pause_save_exit(void);

/* 结算弹窗按钮热区 */
UiRect ui_rect_over_submit(void);
UiRect ui_rect_over_again(void);
UiRect ui_rect_over_menu(void);

/* 排行榜与说明界面按钮热区 */
UiRect ui_rect_rank_filter(int mode_filter);
UiRect ui_rect_rank_search(void);
UiRect ui_rect_rank_export(void);
UiRect ui_rect_rank_back(void);
UiRect ui_rect_help_back(void);

/* 输入事件统一处理入口 */
void ui_handle_mouse_move(GameContext* ctx, int x, int y);
void ui_handle_mouse_down(GameContext* ctx, int x, int y);
void ui_handle_mouse_up(GameContext* ctx, int x, int y);
void ui_handle_key_down(GameContext* ctx, int vk);
void ui_handle_key_up(GameContext* ctx, int vk);

#endif /* JUMP_UI_H */
