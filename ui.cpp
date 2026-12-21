/* ============================================================================
 * ui.cpp —— 界面按钮坐标定义与全场景鼠标/键盘事件分发实现
 * ============================================================================ */

#include "ui.h"
#include "audio.h"
#include "physics.h"
#include "storage.h"
#include <graphics.h>
#include <string.h>

static UiRect make_rect(int x1, int y1, int x2, int y2) {
    UiRect r;
    r.x1 = x1; r.y1 = y1; r.x2 = x2; r.y2 = y2;
    return r;
}

static int pt_in_rect(int x, int y, UiRect r) {
    return (x >= r.x1 && x <= r.x2 && y >= r.y1 && y <= r.y2);
}

/* 清空 InputBox 模态弹窗关闭后可能残留的键鼠消息 */
static void drain_input_messages(void) {
    ExMessage tmp;
    while (peekmessage(&tmp, EX_MOUSE | EX_KEY)) {
        /* 丢弃弹窗期间积压消息 */
    }
}

/* ============================================================================
 * 1. 全界面按钮坐标定义（render.cpp 与 ui.cpp 唯一数据源）
 * ============================================================================ */
UiRect ui_rect_hud_assist(void) { return make_rect(505, 16, 645, 50); }
UiRect ui_rect_hud_theme(void)  { return make_rect(655, 16, 740, 50); }
UiRect ui_rect_hud_sound(void)  { return make_rect(750, 16, 850, 50); }
UiRect ui_rect_hud_pause(void)  { return make_rect(860, 16, 940, 50); }

UiRect ui_rect_menu_mode(int idx) {
    int x1 = 246 + idx * 160;
    return make_rect(x1, 174, x1 + 148, 216);
}
UiRect ui_rect_menu_start(void)    { return make_rect(290, 238, 670, 290); }
UiRect ui_rect_menu_continue(void) { return make_rect(290, 304, 670, 352); }
UiRect ui_rect_menu_rank(void)     { return make_rect(290, 366, 670, 414); }
UiRect ui_rect_menu_help(void)     { return make_rect(290, 428, 670, 476); }
UiRect ui_rect_menu_exit(void)     { return make_rect(290, 490, 670, 538); }

UiRect ui_rect_pause_resume(void)    { return make_rect(340, 236, 620, 288); }
UiRect ui_rect_pause_restart(void)   { return make_rect(340, 306, 620, 358); }
UiRect ui_rect_pause_save_exit(void) { return make_rect(340, 376, 620, 428); }

UiRect ui_rect_over_submit(void) { return make_rect(310, 330, 650, 378); }
UiRect ui_rect_over_again(void)  { return make_rect(310, 392, 650, 440); }
UiRect ui_rect_over_menu(void)   { return make_rect(310, 454, 650, 502); }

UiRect ui_rect_rank_filter(int mode_filter) {
    if (mode_filter < 0) return make_rect(118, 114, 224, 150);
    if (mode_filter == 0) return make_rect(234, 114, 340, 150);
    return make_rect(350, 114, 456, 150);
}
UiRect ui_rect_rank_search(void) { return make_rect(486, 114, 650, 150); }
UiRect ui_rect_rank_export(void) { return make_rect(664, 114, 842, 150); }
UiRect ui_rect_rank_back(void)   { return make_rect(380, 536, 580, 580); }
UiRect ui_rect_help_back(void)   { return make_rect(380, 528, 580, 574); }

/* 公共快捷动作：切换昼夜主题 / 静音 */
static void toggle_theme(GameContext* ctx) {
    ctx->theme = (ctx->theme == THEME_DAY) ? THEME_NIGHT : THEME_DAY;
    audio_play(SFX_CLICK, ctx->sound_enabled);
    physics_show_toast(ctx,
                       ctx->theme == THEME_NIGHT ? "已切换为【夜间霓虹主题】" : "已切换为【日间清新主题】",
                       1.4);
}

static void toggle_sound(GameContext* ctx) {
    ctx->sound_enabled = !ctx->sound_enabled;
    if (ctx->sound_enabled) {
        audio_play(SFX_CLICK, 1);
    }
    physics_show_toast(ctx, ctx->sound_enabled ? "音效已开启" : "音效已静音", 1.2);
}

static void enter_pause(GameContext* ctx) {
    if (ctx->scene != SCENE_PLAYING) return;
    /* 取消正在进行的蓄力，防止恢复后误起跳 */
    if (ctx->player.state == PSTATE_CHARGING) {
        ctx->player.state = PSTATE_IDLE;
        ctx->player.charge_t = 0.0;
        ctx->player.scale_z = 1.0;
    }
    ctx->mouse_charging = 0;
    ctx->space_charging = 0;
    ctx->scene = SCENE_PAUSED;
    audio_play(SFX_CLICK, ctx->sound_enabled);
}

/* ============================================================================
 * 2. 鼠标与键盘事件分发
 * ============================================================================ */
void ui_handle_mouse_move(GameContext* ctx, int x, int y) {
    ctx->mouse_x = x;
    ctx->mouse_y = y;
}

void ui_handle_mouse_down(GameContext* ctx, int x, int y) {
    ctx->mouse_x = x;
    ctx->mouse_y = y;

    if (ctx->scene == SCENE_MENU) {
        int i;
        if (pt_in_rect(x, y, ui_rect_hud_theme())) { toggle_theme(ctx); return; }
        if (pt_in_rect(x, y, ui_rect_hud_sound())) { toggle_sound(ctx); return; }

        for (i = 0; i < 3; i++) {
            if (pt_in_rect(x, y, ui_rect_menu_mode(i))) {
                ctx->mode = (GameMode)i;
                audio_play(SFX_CLICK, ctx->sound_enabled);
                return;
            }
        }
        if (pt_in_rect(x, y, ui_rect_menu_start())) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            physics_start_new_game(ctx, ctx->mode);
            return;
        }
        if (pt_in_rect(x, y, ui_rect_menu_continue())) {
            if (ctx->has_save_file && storage_game_load(ctx)) {
                audio_play(SFX_BONUS, ctx->sound_enabled);
                physics_show_toast(ctx, "已从 save.dat 恢复上次对局进度！", 1.8);
            } else {
                audio_play(SFX_FAIL, ctx->sound_enabled);
                physics_show_toast(ctx, "本地暂无可用存档（游戏中按 P 暂停可保存进度）", 2.0);
            }
            return;
        }
        if (pt_in_rect(x, y, ui_rect_menu_rank())) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            ctx->rank_filter_mode = -1;
            ctx->rank_search[0] = '\0';
            ctx->scene = SCENE_RANK;
            return;
        }
        if (pt_in_rect(x, y, ui_rect_menu_help())) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            ctx->scene = SCENE_HELP;
            return;
        }
        if (pt_in_rect(x, y, ui_rect_menu_exit())) {
            ctx->running = 0;
            return;
        }
        return;
    }

    if (ctx->scene == SCENE_PLAYING) {
        /* 先检查右上角 HUD 快捷按钮，避免点按钮时误触发蓄力 */
        if (pt_in_rect(x, y, ui_rect_hud_assist())) { physics_toggle_assist(ctx); return; }
        if (pt_in_rect(x, y, ui_rect_hud_theme()))  { toggle_theme(ctx); return; }
        if (pt_in_rect(x, y, ui_rect_hud_sound()))  { toggle_sound(ctx); return; }
        if (pt_in_rect(x, y, ui_rect_hud_pause()))  { enter_pause(ctx); return; }

        /* 点击画布空白区域开始蓄力 */
        if (!ctx->space_charging) {
            ctx->mouse_charging = 1;
            physics_begin_charge(ctx);
        }
        return;
    }

    if (ctx->scene == SCENE_PAUSED) {
        if (pt_in_rect(x, y, ui_rect_pause_resume())) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            ctx->scene = SCENE_PLAYING;
            return;
        }
        if (pt_in_rect(x, y, ui_rect_pause_restart())) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            physics_start_new_game(ctx, ctx->mode);
            return;
        }
        if (pt_in_rect(x, y, ui_rect_pause_save_exit())) {
            if (storage_game_save(ctx)) {
                ctx->has_save_file = 1;
                audio_play(SFX_BONUS, ctx->sound_enabled);
                physics_show_toast(ctx, "当前完整局面与方块链表已保存到 save.dat", 2.2);
            } else {
                audio_play(SFX_FAIL, ctx->sound_enabled);
                physics_show_toast(ctx, "存档写入失败，请检查目录写权限", 2.0);
            }
            ctx->scene = SCENE_MENU;
            return;
        }
        return;
    }

    if (ctx->scene == SCENE_GAMEOVER) {
        if (pt_in_rect(x, y, ui_rect_over_submit())) {
            if (!ctx->score_submitted) {
                char input_name[MAX_NAME_LEN];
                memset(input_name, 0, sizeof(input_name));
                if (InputBox(input_name, MAX_NAME_LEN,
                             "请输入你的昵称（将保存到 rank.dat 排行榜）：",
                             "录入荣誉排行榜", "玩家1", 320, 0, false)) {
                    storage_rank_add(&ctx->ranks, input_name, ctx->score, ctx->max_combo, ctx->mode);
                    ctx->score_submitted = 1;
                    audio_play(SFX_BONUS, ctx->sound_enabled);
                    physics_show_toast(ctx, "战绩已成功录入排行榜并按分数排序！", 2.0);
                }
                drain_input_messages();
            } else {
                audio_play(SFX_CLICK, ctx->sound_enabled);
                ctx->rank_filter_mode = (int)ctx->mode;
                ctx->rank_search[0] = '\0';
                ctx->scene = SCENE_RANK;
            }
            return;
        }
        if (pt_in_rect(x, y, ui_rect_over_again())) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            physics_start_new_game(ctx, ctx->mode);
            return;
        }
        if (pt_in_rect(x, y, ui_rect_over_menu())) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            ctx->scene = SCENE_MENU;
            return;
        }
        return;
    }

    if (ctx->scene == SCENE_RANK) {
        if (pt_in_rect(x, y, ui_rect_rank_filter(-1))) {
            ctx->rank_filter_mode = -1;
            audio_play(SFX_CLICK, ctx->sound_enabled);
            return;
        }
        if (pt_in_rect(x, y, ui_rect_rank_filter(0))) {
            ctx->rank_filter_mode = 0;
            audio_play(SFX_CLICK, ctx->sound_enabled);
            return;
        }
        if (pt_in_rect(x, y, ui_rect_rank_filter(1))) {
            ctx->rank_filter_mode = 1;
            audio_play(SFX_CLICK, ctx->sound_enabled);
            return;
        }
        if (pt_in_rect(x, y, ui_rect_rank_search())) {
            if (ctx->rank_search[0] != '\0') {
                ctx->rank_search[0] = '\0';
                audio_play(SFX_CLICK, ctx->sound_enabled);
                physics_show_toast(ctx, "已清除昵称检索条件", 1.2);
            } else {
                char key[MAX_NAME_LEN];
                memset(key, 0, sizeof(key));
                if (InputBox(key, MAX_NAME_LEN,
                             "请输入要查找的玩家昵称关键字（支持模糊匹配）：",
                             "按昵称检索排行榜", "", 320, 0, false)) {
                    strncpy(ctx->rank_search, key, MAX_NAME_LEN - 1);
                    ctx->rank_search[MAX_NAME_LEN - 1] = '\0';
                    audio_play(SFX_CLICK, ctx->sound_enabled);
                }
                drain_input_messages();
            }
            return;
        }
        if (pt_in_rect(x, y, ui_rect_rank_export())) {
            if (storage_rank_export_csv(&ctx->ranks, RANK_CSV_FILE)) {
                audio_play(SFX_BONUS, ctx->sound_enabled);
                physics_show_toast(ctx, "已导出 rank.csv（可用 Excel 直接打开查看）", 2.2);
            } else {
                audio_play(SFX_FAIL, ctx->sound_enabled);
                physics_show_toast(ctx, "导出 CSV 失败，请确认文件未被 Excel 占用", 2.2);
            }
            return;
        }
        if (pt_in_rect(x, y, ui_rect_rank_back())) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            ctx->scene = SCENE_MENU;
            return;
        }
        return;
    }

    if (ctx->scene == SCENE_HELP) {
        if (pt_in_rect(x, y, ui_rect_help_back())) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            ctx->scene = SCENE_MENU;
            return;
        }
    }
}

void ui_handle_mouse_up(GameContext* ctx, int x, int y) {
    ctx->mouse_x = x;
    ctx->mouse_y = y;

    if (ctx->mouse_charging) {
        ctx->mouse_charging = 0;
        if (ctx->scene == SCENE_PLAYING && !ctx->space_charging) {
            physics_release_jump(ctx);
        }
    }
}

void ui_handle_key_down(GameContext* ctx, int vk) {
    /* 全局快捷热键：T 切换昼夜主题，M 切换静音 */
    if (vk == 'T') {
        toggle_theme(ctx);
        return;
    }
    if (vk == 'M') {
        toggle_sound(ctx);
        return;
    }

    if (ctx->scene == SCENE_PLAYING) {
        if (vk == VK_SPACE) {
            /* 忽略按住空格时系统自动触发的重复 WM_KEYDOWN */
            if (!ctx->space_charging && !ctx->mouse_charging) {
                ctx->space_charging = 1;
                physics_begin_charge(ctx);
            }
        } else if (vk == 'H') {
            physics_toggle_assist(ctx);
        } else if (vk == 'P' || vk == VK_ESCAPE) {
            enter_pause(ctx);
        }
    } else if (ctx->scene == SCENE_PAUSED) {
        if (vk == 'P' || vk == VK_ESCAPE) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            ctx->scene = SCENE_PLAYING;
        }
    } else if (ctx->scene == SCENE_RANK || ctx->scene == SCENE_HELP) {
        if (vk == VK_ESCAPE) {
            audio_play(SFX_CLICK, ctx->sound_enabled);
            ctx->scene = SCENE_MENU;
        }
    }
}

void ui_handle_key_up(GameContext* ctx, int vk) {
    if (vk == VK_SPACE && ctx->space_charging) {
        ctx->space_charging = 0;
        if (ctx->scene == SCENE_PLAYING && !ctx->mouse_charging) {
            physics_release_jump(ctx);
        }
    }
}
