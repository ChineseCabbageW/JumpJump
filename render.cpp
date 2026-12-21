/* ============================================================================
 * render.cpp —— EasyX 双缓冲程序化伪 3D 渲染管线（零外部贴图）
 * ============================================================================ */

#include "render.h"
#include "physics.h"
#include "ui.h"
#include <graphics.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* 颜色亮度缩放工具（生成立体方块顶面/左暗面/右亮面） */
static COLORREF shade_color(COLORREF c, double factor) {
    int r = (int)(GetRValue(c) * factor);
    int g = (int)(GetGValue(c) * factor);
    int b = (int)(GetBValue(c) * factor);
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    return RGB(r, g, b);
}

/* 线性颜色混合 */
static COLORREF lerp_color(COLORREF a, COLORREF b, double t) {
    int r, g, bl;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    r  = (int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t);
    g  = (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t);
    bl = (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t);
    return RGB(r, g, bl);
}

/* 设置抗锯齿微软雅黑字体 */
static void set_ui_font(int height, int bold) {
    LOGFONT f;
    gettextstyle(&f);
    f.lfHeight = height;
    f.lfWidth = 0;
    f.lfWeight = bold ? FW_BOLD : FW_NORMAL;
    f.lfQuality = ANTIALIASED_QUALITY;
    strncpy(f.lfFaceName, "微软雅黑", LF_FACESIZE - 1);
    f.lfFaceName[LF_FACESIZE - 1] = '\0';
    settextstyle(&f);
}

/* 在指定矩形居中绘制单行文字 */
static void draw_centered_text(const UiRect* r, const char* text, COLORREF color,
                               int font_size, int bold) {
    RECT rc;
    rc.left = r->x1;
    rc.top = r->y1;
    rc.right = r->x2;
    rc.bottom = r->y2;
    set_ui_font(font_size, bold);
    settextcolor(color);
    drawtext(text, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/* 判断鼠标是否悬停在按钮矩形内 */
static int is_hovered(const GameContext* ctx, const UiRect* r) {
    return (ctx->mouse_x >= r->x1 && ctx->mouse_x <= r->x2 &&
            ctx->mouse_y >= r->y1 && ctx->mouse_y <= r->y2);
}

/* 绘制圆角现代按钮（带阴影、悬停高亮、选中态） */
static void draw_button(const GameContext* ctx, const UiRect* r, const char* label,
                        COLORREF bg, COLORREF text_col, int active, int font_size) {
    int hov = is_hovered(ctx, r);
    COLORREF fill_col = active ? shade_color(bg, 1.15) : (hov ? shade_color(bg, 1.08) : bg);
    COLORREF border_col = active ? RGB(255, 215, 70) : shade_color(bg, 0.78);
    COLORREF shadow_col = (ctx->theme == THEME_NIGHT) ? RGB(10, 12, 24) : RGB(195, 202, 214);

    /* 轻微底部投影 */
    setfillcolor(shadow_col);
    solidroundrect(r->x1 + 2, r->y1 + 4, r->x2 + 2, r->y2 + 4, 14, 14);

    /* 按钮主体 */
    setfillcolor(fill_col);
    setlinecolor(border_col);
    setlinestyle(PS_SOLID, active ? 3 : 2);
    fillroundrect(r->x1, r->y1, r->x2, r->y2, 14, 14);

    draw_centered_text(r, label, text_col, font_size, 1);
}

/* ============================================================================
 * 1. 昼夜主题渐变背景与氛围装饰
 * ============================================================================ */
static void render_background(const GameContext* ctx) {
    COLORREF top_col = (ctx->theme == THEME_NIGHT) ? RGB(18, 22, 46) : RGB(224, 238, 250);
    COLORREF bot_col = (ctx->theme == THEME_NIGHT) ? RGB(38, 30, 68) : RGB(248, 240, 230);
    int band_h = 8;
    int y;

    for (y = 0; y < WIN_HEIGHT; y += band_h) {
        double t = (double)y / (double)WIN_HEIGHT;
        setfillcolor(lerp_color(top_col, bot_col, t));
        solidrectangle(0, y, WIN_WIDTH, y + band_h);
    }

    if (ctx->theme == THEME_NIGHT) {
        /* 夜间主题：固定种子柔和闪烁星点 */
        int i;
        for (i = 0; i < 42; i++) {
            int sx = (i * 197 + 43) % WIN_WIDTH;
            int sy = (i * 113 + 29) % (WIN_HEIGHT - 120);
            double twinkle = 0.5 + 0.5 * sin(ctx->elapsed_time * (1.8 + (i % 4) * 0.5) + i);
            int lum = (int)(130 + 120 * twinkle);
            int rad = (i % 7 == 0) ? 2 : 1;
            setfillcolor(RGB(lum, lum, (lum + 25 > 255) ? 255 : lum + 25));
            solidcircle(sx, sy, rad);
        }
    } else {
        /* 日间主题：远景柔和云晕几何圆 */
        setfillcolor(RGB(238, 245, 252));
        solidcircle(150, 120, 62);
        solidcircle(205, 130, 44);
        solidcircle(790, 95, 56);
        solidcircle(840, 110, 38);
    }
}

/* 根据主题与方块类型选取主色 */
static COLORREF get_block_base_color(const GameContext* ctx, const BlockNode* b) {
    static const COLORREF day_palette[6] = {
        RGB(116, 185, 255), /* 晴空蓝 */
        RGB(129, 236, 186), /* 薄荷绿 */
        RGB(255, 190, 118), /* 奶油杏 */
        RGB(255, 159, 178), /* 樱花粉 */
        RGB(162, 155, 254), /* 薰衣草紫 */
        RGB(245, 246, 250)  /* 瓷白 */
    };
    static const COLORREF night_palette[6] = {
        RGB(58, 134, 255),  /* 霓虹蓝 */
        RGB(0, 184, 148),   /* 翡翠青 */
        RGB(225, 112, 85),  /* 珊瑚橙 */
        RGB(232, 67, 147),  /* 玫红 */
        RGB(108, 92, 231),  /* 电光紫 */
        RGB(116, 125, 140)  /* 暗钢灰 */
    };

    if (b->kind == KIND_BONUS_CUBE)  return RGB(240, 242, 245);
    if (b->kind == KIND_BONUS_MUSIC) return RGB(236, 195, 118);
    if (b->kind == KIND_BONUS_SHOP)  return RGB(248, 244, 234);
    if (b->kind == KIND_MOVING) {
        return (ctx->theme == THEME_NIGHT) ? RGB(0, 206, 201) : RGB(72, 219, 251);
    }
    if (b->kind == KIND_TIMED) {
        double rem = b->life_limit - b->stay_timer;
        if (b->timer_active && rem < 1.0) {
            return RGB(255, 94, 87); /* 即将坍塌变红警告 */
        }
        return (ctx->theme == THEME_NIGHT) ? RGB(230, 126, 34) : RGB(253, 167, 94);
    }

    return (ctx->theme == THEME_NIGHT)
           ? night_palette[b->color_idx % 6]
           : day_palette[b->color_idx % 6];
}

/* ============================================================================
 * 2. 立体方块绘制（长方体 / 圆柱体 + 3 种彩蛋纹样 + 移动箭头 + 限时条）
 * ============================================================================ */

/* 绘制长方体彩蛋“魔方”的 3x3 等轴测网格贴片 */
static void draw_rubik_decal(const GameContext* ctx, const BlockNode* b, double z_top) {
    static const COLORREF top_c[9] = {
        RGB(235, 77, 75),  RGB(249, 202, 36), RGB(46, 134, 222),
        RGB(106, 176, 76), RGB(255, 255, 255),RGB(240, 147, 43),
        RGB(46, 134, 222), RGB(235, 77, 75),  RGB(249, 202, 36)
    };
    double r = b->radius;
    double step = (2.0 * r) / 3.0;
    int ix, iy;

    setlinecolor(RGB(40, 44, 52));
    setlinestyle(PS_SOLID, 1);

    for (ix = 0; ix < 3; ix++) {
        for (iy = 0; iy < 3; iy++) {
            double x0 = b->x - r + ix * step + 1.5;
            double x1 = b->x - r + (ix + 1) * step - 1.5;
            double y0 = b->y - r + iy * step + 1.5;
            double y1 = b->y - r + (iy + 1) * step - 1.5;
            POINT pts[4];
            double sx, sy;

            iso_world_to_screen(ctx, x1, y1, z_top, &sx, &sy); pts[0].x = (LONG)sx; pts[0].y = (LONG)sy;
            iso_world_to_screen(ctx, x1, y0, z_top, &sx, &sy); pts[1].x = (LONG)sx; pts[1].y = (LONG)sy;
            iso_world_to_screen(ctx, x0, y0, z_top, &sx, &sy); pts[2].x = (LONG)sx; pts[2].y = (LONG)sy;
            iso_world_to_screen(ctx, x0, y1, z_top, &sx, &sy); pts[3].x = (LONG)sx; pts[3].y = (LONG)sy;

            setfillcolor(top_c[ix * 3 + iy]);
            fillpolygon(pts, 4);
        }
    }
}

/* 绘制长方体彩蛋“便利店”的蓝白条纹顶篷与暖色小窗 */
static void draw_shop_decal(const GameContext* ctx, const BlockNode* b, double z_top) {
    double r = b->radius;
    double sx, sy;
    POINT pts[4];
    int i;

    /* 顶面浅蓝招牌框 */
    iso_world_to_screen(ctx, b->x + r * 0.72, b->y + r * 0.72, z_top, &sx, &sy); pts[0].x = (LONG)sx; pts[0].y = (LONG)sy;
    iso_world_to_screen(ctx, b->x + r * 0.72, b->y - r * 0.72, z_top, &sx, &sy); pts[1].x = (LONG)sx; pts[1].y = (LONG)sy;
    iso_world_to_screen(ctx, b->x - r * 0.72, b->y - r * 0.72, z_top, &sx, &sy); pts[2].x = (LONG)sx; pts[2].y = (LONG)sy;
    iso_world_to_screen(ctx, b->x - r * 0.72, b->y + r * 0.72, z_top, &sx, &sy); pts[3].x = (LONG)sx; pts[3].y = (LONG)sy;
    setlinecolor(RGB(41, 128, 185));
    setlinestyle(PS_SOLID, 2);
    polygon(pts, 4);

    /* 右前侧面蓝白条纹雨篷 */
    for (i = 0; i < 4; i++) {
        double x0 = b->x - r + (2.0 * r) * i / 4.0;
        double x1 = b->x - r + (2.0 * r) * (i + 1) / 4.0;
        iso_world_to_screen(ctx, x0, b->y - r, z_top, &sx, &sy);        pts[0].x = (LONG)sx; pts[0].y = (LONG)sy;
        iso_world_to_screen(ctx, x1, b->y - r, z_top, &sx, &sy);        pts[1].x = (LONG)sx; pts[1].y = (LONG)sy;
        iso_world_to_screen(ctx, x1, b->y - r, z_top - 14.0, &sx, &sy); pts[2].x = (LONG)sx; pts[2].y = (LONG)sy;
        iso_world_to_screen(ctx, x0, b->y - r, z_top - 14.0, &sx, &sy); pts[3].x = (LONG)sx; pts[3].y = (LONG)sy;
        setfillcolor((i % 2 == 0) ? RGB(41, 128, 185) : RGB(248, 250, 252));
        solidpolygon(pts, 4);
    }

    /* 暖色橱窗 */
    iso_world_to_screen(ctx, b->x - r * 0.55, b->y - r, z_top - 18.0, &sx, &sy); pts[0].x = (LONG)sx; pts[0].y = (LONG)sy;
    iso_world_to_screen(ctx, b->x + r * 0.55, b->y - r, z_top - 18.0, &sx, &sy); pts[1].x = (LONG)sx; pts[1].y = (LONG)sy;
    iso_world_to_screen(ctx, b->x + r * 0.55, b->y - r, z_top - 34.0, &sx, &sy); pts[2].x = (LONG)sx; pts[2].y = (LONG)sy;
    iso_world_to_screen(ctx, b->x - r * 0.55, b->y - r, z_top - 34.0, &sx, &sy); pts[3].x = (LONG)sx; pts[3].y = (LONG)sy;
    setfillcolor(RGB(255, 224, 130));
    solidpolygon(pts, 4);
}

/* 绘制圆柱体彩蛋“音乐盒”的顶面黑胶唱片与金色中心轴 */
static void draw_music_decal(double cx, double cy, double rx, double ry) {
    setfillcolor(RGB(45, 52, 54));
    solidellipse((int)(cx - rx * 0.72), (int)(cy - ry * 0.72),
                 (int)(cx + rx * 0.72), (int)(cy + ry * 0.72));
    setlinecolor(RGB(99, 110, 114));
    setlinestyle(PS_SOLID, 1);
    ellipse((int)(cx - rx * 0.52), (int)(cy - ry * 0.52),
            (int)(cx + rx * 0.52), (int)(cy + ry * 0.52));
    setfillcolor(RGB(241, 196, 15));
    solidellipse((int)(cx - rx * 0.24), (int)(cy - ry * 0.24),
                 (int)(cx + rx * 0.24), (int)(cy + ry * 0.24));
    setfillcolor(RGB(45, 52, 54));
    solidcircle((int)cx, (int)cy, 3);
}

static void render_block(const GameContext* ctx, const BlockNode* b) {
    COLORREF base_col = get_block_base_color(ctx, b);
    COLORREF top_col  = base_col;
    COLORREF left_col = shade_color(base_col, 0.70);
    COLORREF right_col = shade_color(base_col, 0.85);
    COLORREF rim_col  = (ctx->theme == THEME_NIGHT)
                        ? shade_color(base_col, 1.25)
                        : shade_color(base_col, 0.78);
    COLORREF shadow_col = (ctx->theme == THEME_NIGHT) ? RGB(14, 16, 32) : RGB(205, 210, 218);

    double shake_x = 0.0;
    double z_top = b->z_offset;
    double z_bot = b->z_offset - b->height;
    double cx, cy;

    /* 限时方块临近坍塌时的紧张抖动 */
    if (b->kind == KIND_TIMED && b->timer_active && !b->collapsed) {
        double rem = b->life_limit - b->stay_timer;
        if (rem < 1.0) {
            shake_x = sin(ctx->elapsed_time * 55.0) * 3.5;
        }
    }

    if (b->shape == SHAPE_CUBOID) {
        double r = b->radius;
        double sx, sy;
        POINT top_pts[4], left_pts[4], right_pts[4], sh_pts[4];
        int i;

        /* 4 个顶面角点：N(+r,+r), E(+r,-r), S(-r,-r), W(-r,+r) */
        iso_world_to_screen(ctx, b->x + r, b->y + r, z_top, &sx, &sy); top_pts[0].x = (LONG)(sx + shake_x); top_pts[0].y = (LONG)sy;
        iso_world_to_screen(ctx, b->x + r, b->y - r, z_top, &sx, &sy); top_pts[1].x = (LONG)(sx + shake_x); top_pts[1].y = (LONG)sy;
        iso_world_to_screen(ctx, b->x - r, b->y - r, z_top, &sx, &sy); top_pts[2].x = (LONG)(sx + shake_x); top_pts[2].y = (LONG)sy;
        iso_world_to_screen(ctx, b->x - r, b->y + r, z_top, &sx, &sy); top_pts[3].x = (LONG)(sx + shake_x); top_pts[3].y = (LONG)sy;

        /* 底部投影 */
        if (!b->collapsed) {
            for (i = 0; i < 4; i++) {
                sh_pts[i].x = top_pts[i].x + 12;
                sh_pts[i].y = top_pts[i].y + (LONG)b->height + 8;
            }
            setfillcolor(shadow_col);
            solidpolygon(sh_pts, 4);
        }

        /* 左前暗面：W -> S -> S_bot -> W_bot */
        left_pts[0] = top_pts[3];
        left_pts[1] = top_pts[2];
        left_pts[2].x = top_pts[2].x; left_pts[2].y = top_pts[2].y + (LONG)b->height;
        left_pts[3].x = top_pts[3].x; left_pts[3].y = top_pts[3].y + (LONG)b->height;
        setfillcolor(left_col);
        solidpolygon(left_pts, 4);

        /* 右前中亮面：S -> E -> E_bot -> S_bot */
        right_pts[0] = top_pts[2];
        right_pts[1] = top_pts[1];
        right_pts[2].x = top_pts[1].x; right_pts[2].y = top_pts[1].y + (LONG)b->height;
        right_pts[3].x = top_pts[2].x; right_pts[3].y = top_pts[2].y + (LONG)b->height;
        setfillcolor(right_col);
        solidpolygon(right_pts, 4);

        /* 顶面 */
        setfillcolor(top_col);
        solidpolygon(top_pts, 4);

        /* 彩蛋纹样 */
        if (b->kind == KIND_BONUS_CUBE) {
            draw_rubik_decal(ctx, b, z_top);
        } else if (b->kind == KIND_BONUS_SHOP) {
            draw_shop_decal(ctx, b, z_top);
        }

        /* 顶部棱边勾线增强 3D 质感 */
        setlinecolor(rim_col);
        setlinestyle(PS_SOLID, 1);
        polygon(top_pts, 4);
    } else {
        /* 圆柱体：世界圆在等轴测下为水平椭圆 rx = r*COS30*SQRT2, ry = r*SIN30*SQRT2 */
        double rx = b->radius * ISO_COS30 * JUMP_SQRT2;
        double ry = b->radius * ISO_SIN30 * JUMP_SQRT2;
        double bx_s, by_s;
        int x_i;

        iso_world_to_screen(ctx, b->x, b->y, z_top, &cx, &cy);
        cx += shake_x;
        iso_world_to_screen(ctx, b->x, b->y, z_bot, &bx_s, &by_s);
        bx_s += shake_x;

        /* 底部投影 */
        if (!b->collapsed) {
            setfillcolor(shadow_col);
            solidellipse((int)(bx_s - rx + 12), (int)(by_s - ry + 8),
                         (int)(bx_s + rx + 12), (int)(by_s + ry + 8));
        }

        /* 圆柱底部椭圆 */
        setfillcolor(left_col);
        solidellipse((int)(bx_s - rx), (int)(by_s - ry),
                     (int)(bx_s + rx), (int)(by_s + ry));

        /* 圆柱侧面柱体：按水平位置做柔和圆柱明暗渐变 */
        for (x_i = (int)(-rx); x_i <= (int)rx; x_i += 2) {
            double u = (x_i + rx) / (2.0 * rx); /* 0 左暗 -> 0.7 亮 -> 1 略暗 */
            double shade = 0.68 + 0.24 * sin(u * JUMP_PI * 0.85);
            setlinecolor(shade_color(base_col, shade));
            setlinestyle(PS_SOLID, 2);
            line((int)(cx + x_i), (int)cy, (int)(cx + x_i), (int)by_s);
        }

        /* 圆柱顶面椭圆 */
        setfillcolor(top_col);
        setlinecolor(rim_col);
        setlinestyle(PS_SOLID, 1);
        fillellipse((int)(cx - rx), (int)(cy - ry),
                    (int)(cx + rx), (int)(cy + ry));

        if (b->kind == KIND_BONUS_MUSIC) {
            draw_music_decal(cx, cy, rx, ry);
        }
    }

    /* 绘制中心精准靶心提示圆点 + 移动/限时/彩蛋状态标识 */
    iso_world_to_screen(ctx, b->x, b->y, z_top, &cx, &cy);
    cx += shake_x;

    if (b == ctx->next_block && b->kind != KIND_BONUS_MUSIC) {
        /* 下一目标方块中心微弱白点，引导玩家瞄准连击 */
        setfillcolor((ctx->theme == THEME_NIGHT) ? RGB(255, 240, 150) : RGB(255, 255, 255));
        solidellipse((int)(cx - 5), (int)(cy - 3), (int)(cx + 5), (int)(cy + 3));
    }

    if (b->kind == KIND_MOVING) {
        /* 移动方块顶面绘制双向滑动小箭头 */
        double ax, ay, bx, by;
        double d = b->radius * 0.48;
        iso_world_to_screen(ctx, b->x - (b->dir_from_prev == 0 ? d : 0),
                            b->y - (b->dir_from_prev == 1 ? d : 0), z_top, &ax, &ay);
        iso_world_to_screen(ctx, b->x + (b->dir_from_prev == 0 ? d : 0),
                            b->y + (b->dir_from_prev == 1 ? d : 0), z_top, &bx, &by);
        setlinecolor(RGB(255, 255, 255));
        setlinestyle(PS_SOLID, 2);
        line((int)ax, (int)ay, (int)bx, (int)by);
        solidcircle((int)ax, (int)ay, 3);
        solidcircle((int)bx, (int)by, 3);
    }

    /* 限时坍塌方块：顶部显示剩余时间进度条 */
    if (b->kind == KIND_TIMED && !b->collapsed) {
        double ratio = 1.0 - (b->stay_timer / b->life_limit);
        int bar_w = 54;
        int bx1 = (int)cx - bar_w / 2;
        int by1 = (int)cy - 34;
        if (ratio < 0.0) ratio = 0.0;
        if (b->timer_active) {
            setfillcolor(RGB(40, 44, 52));
            solidroundrect(bx1 - 2, by1 - 2, bx1 + bar_w + 2, by1 + 9, 5, 5);
            setfillcolor(ratio < 0.3 ? RGB(255, 71, 87) : RGB(255, 200, 55));
            solidroundrect(bx1, by1, bx1 + (int)(bar_w * ratio), by1 + 7, 4, 4);
        } else {
            /* 尚未踩上时显示微型“限时”小标 */
            set_ui_font(13, 1);
            settextcolor(RGB(255, 255, 255));
            outtextxy((int)cx - 14, (int)cy - 12, "限时");
        }
    }

    /* 彩蛋方块：停留蓄能进度弧（2 秒满触发加分） */
    if ((b->kind == KIND_BONUS_CUBE || b->kind == KIND_BONUS_MUSIC || b->kind == KIND_BONUS_SHOP) &&
        !b->bonus_claimed && b == ctx->cur_block && b->stay_timer > 0.05) {
        double prog = b->stay_timer / BONUS_STAY_TIME;
        if (prog > 1.0) prog = 1.0;
        setlinecolor(RGB(255, 215, 0));
        setlinestyle(PS_SOLID, 3);
        arc((int)cx - 24, (int)cy - 68, (int)cx + 24, (int)cy - 20,
            JUMP_PI * 0.5, JUMP_PI * 0.5 + 2.0 * JUMP_PI * prog);
    }
}

/* ============================================================================
 * 3. 棋子绘制（经典跳一跳小人：底座阴影 + 弹性压缩机身 + 球形头 + 空中翻转）
 * ============================================================================ */

/* 绕基准点旋转二维偏移 */
static void rot_pt(double ox, double oy, double ang, double cx, double cy, POINT* out) {
    double c = cos(ang);
    double s = sin(ang);
    out->x = (LONG)(cx + ox * c - oy * s);
    out->y = (LONG)(cy + ox * s + oy * c);
}

static void render_player(const GameContext* ctx) {
    const Player* p = &ctx->player;
    double cur_z_off = (ctx->cur_block != NULL &&
                        (p->state == PSTATE_IDLE || p->state == PSTATE_CHARGING))
                       ? ctx->cur_block->z_offset : 0.0;
    double gx, gy, px, py;
    double width_scale = 1.0 + (1.0 - p->scale_z) * 0.45; /* 下压时体积守恒略微变宽 */
    double body_h = 34.0 * p->scale_z;
    double pivot_x, pivot_y;
    double ang = p->tilt_angle;
    POINT body[4];
    POINT head_c, gloss_c;

    /* 1. 方块顶面投影阴影（起跳高度越高，阴影越收窄） */
    if (p->z >= -4.0) {
        double sh_scale = 1.0 - (p->z / 300.0);
        if (sh_scale < 0.35) sh_scale = 0.35;
        iso_world_to_screen(ctx, p->x, p->y, cur_z_off, &gx, &gy);
        setfillcolor((ctx->theme == THEME_NIGHT) ? RGB(12, 14, 28) : RGB(150, 158, 172));
        solidellipse((int)(gx - 12 * sh_scale), (int)(gy - 6 * sh_scale),
                     (int)(gx + 12 * sh_scale), (int)(gy + 6 * sh_scale));
    }

    /* 2. 计算棋子脚底屏幕坐标与旋转枢轴 */
    iso_world_to_screen(ctx, p->x, p->y, p->z + cur_z_off, &px, &py);
    if (p->state == PSTATE_JUMPING) {
        /* 空中翻转绕身体中点旋转 */
        pivot_x = px;
        pivot_y = py - body_h * 0.65;
    } else {
        /* 站立或边缘侧翻绕脚底旋转 */
        pivot_x = px;
        pivot_y = py;
    }

    /* 3. 棋子梯形圆润机身 */
    {
        double dy_base = (p->state == PSTATE_JUMPING) ? (body_h * 0.65) : 0.0;
        double top_y = dy_base - body_h;
        double bot_w = 11.5 * width_scale;
        double top_w = 5.5 * width_scale;

        rot_pt(-top_w, top_y,  ang, pivot_x, pivot_y, &body[0]);
        rot_pt( top_w, top_y,  ang, pivot_x, pivot_y, &body[1]);
        rot_pt( bot_w, dy_base, ang, pivot_x, pivot_y, &body[2]);
        rot_pt(-bot_w, dy_base, ang, pivot_x, pivot_y, &body[3]);

        /* 机身深靛蓝紫色 */
        setfillcolor((ctx->theme == THEME_NIGHT) ? RGB(130, 108, 255) : RGB(62, 58, 118));
        setlinecolor((ctx->theme == THEME_NIGHT) ? RGB(200, 190, 255) : RGB(40, 36, 82));
        setlinestyle(PS_SOLID, 1);
        fillpolygon(body, 4);

        /* 底座圆润收口 */
        if (p->state != PSTATE_JUMPING && p->state != PSTATE_FALL_EDGE) {
            setfillcolor((ctx->theme == THEME_NIGHT) ? RGB(105, 86, 230) : RGB(52, 48, 102));
            solidellipse((int)(px - bot_w), (int)(py - 4), (int)(px + bot_w), (int)(py + 5));
        }

        /* 球形头部 + 白色高光点 */
        rot_pt(0.0, top_y - 10.0, ang, pivot_x, pivot_y, &head_c);
        rot_pt(-3.0, top_y - 13.0, ang, pivot_x, pivot_y, &gloss_c);
        setfillcolor((ctx->theme == THEME_NIGHT) ? RGB(158, 138, 255) : RGB(78, 72, 145));
        fillcircle(head_c.x, head_c.y, 10);
        setfillcolor(RGB(255, 255, 255));
        solidcircle(gloss_c.x, gloss_c.y, 2);
    }
}

/* ============================================================================
 * 4. 辅助线抛物线预测、波纹、粒子与飘字渲染
 * ============================================================================ */
static void render_aim_assist(const GameContext* ctx) {
    int i;
    double wx, wy, wz, sx, sy;

    if (!ctx->assist_armed) return;
    if (ctx->player.state != PSTATE_CHARGING) return;
    if (ctx->player.charge_t < 0.03) return;

    /* 采样 12 个等距抛物线虚线点 */
    for (i = 1; i <= 12; i++) {
        double u = (double)i / 12.0;
        physics_predict_point(ctx, u, &wx, &wy, &wz);
        iso_world_to_screen(ctx, wx, wy, wz, &sx, &sy);
        setfillcolor((i == 12) ? RGB(255, 215, 0) : RGB(255, 235, 120));
        solidcircle((int)sx, (int)sy, (i == 12) ? 4 : 3);
    }

    /* 预测落点光圈（u = 1.0, z = 0） */
    physics_predict_point(ctx, 1.0, &wx, &wy, &wz);
    iso_world_to_screen(ctx, wx, wy, 0.0, &sx, &sy);
    setlinecolor(RGB(255, 215, 0));
    setlinestyle(PS_SOLID, 2);
    ellipse((int)(sx - 16), (int)(sy - 9), (int)(sx + 16), (int)(sy + 9));
    ellipse((int)(sx - 8), (int)(sy - 5), (int)(sx + 8), (int)(sy + 5));
}

static void render_effects(const GameContext* ctx) {
    int i;
    double sx, sy;

    /* 中心命中扩散波纹 */
    if (ctx->ripple.active) {
        double rx = ctx->ripple.radius * ISO_COS30 * JUMP_SQRT2;
        double ry = ctx->ripple.radius * ISO_SIN30 * JUMP_SQRT2;
        iso_world_to_screen(ctx, ctx->ripple.x, ctx->ripple.y, 1.0, &sx, &sy);
        setlinecolor(ctx->ripple.color);
        setlinestyle(PS_SOLID, 2);
        ellipse((int)(sx - rx), (int)(sy - ry), (int)(sx + rx), (int)(sy + ry));
    }

    /* 粒子 */
    for (i = 0; i < MAX_PARTICLES; i++) {
        const Particle* pt = &ctx->particles[i];
        if (!pt->active) continue;
        iso_world_to_screen(ctx, pt->x, pt->y, pt->z, &sx, &sy);
        setfillcolor(pt->color);
        solidcircle((int)sx, (int)sy, pt->size);
    }

    /* 飘字 */
    set_ui_font(22, 1);
    for (i = 0; i < MAX_FLOAT_TEXTS; i++) {
        const FloatingText* ft = &ctx->float_texts[i];
        int tw;
        if (!ft->active) continue;
        iso_world_to_screen(ctx, ft->x, ft->y, ft->z, &sx, &sy);
        tw = textwidth(ft->text);
        /* 轻微文字暗影提高辨识度 */
        settextcolor((ctx->theme == THEME_NIGHT) ? RGB(10, 12, 24) : RGB(220, 224, 232));
        outtextxy((int)sx - tw / 2 + 1, (int)sy + 1, ft->text);
        settextcolor(ft->color);
        outtextxy((int)sx - tw / 2, (int)sy, ft->text);
    }
}

/* 画家算法渲染整个 3D 世界（从链表尾部最远块到头部最近块反向绘制） */
static void render_world(const GameContext* ctx) {
    const BlockNode* arr[MAX_BLOCKS_KEEP + 8];
    int n = 0;
    const BlockNode* p = ctx->blocks.head;
    int player_drawn = 0;
    double p_depth = ctx->player.x + ctx->player.y;
    int i;

    while (p != NULL && n < (MAX_BLOCKS_KEEP + 8)) {
        arr[n++] = p;
        p = p->next;
    }

    /* 反向遍历：大 (x+y) 在远景先画，小 (x+y) 在近景后画 */
    for (i = n - 1; i >= 0; i--) {
        /* 若棋子正在低空坠落且位于当前方块后方，按真实深度穿插绘制 */
        if (!player_drawn && ctx->player.z < -4.0 && p_depth > (arr[i]->x + arr[i]->y)) {
            render_player(ctx);
            player_drawn = 1;
        }
        render_block(ctx, arr[i]);
    }

    render_aim_assist(ctx);

    if (!player_drawn) {
        render_player(ctx);
    }

    render_effects(ctx);
}

/* ============================================================================
 * 5. HUD 与各场景 UI 界面渲染
 * ============================================================================ */
static const char* get_mode_name(GameMode mode) {
    if (mode == MODE_HARD) return "极速困难";
    if (mode == MODE_ZEN)  return "禅意无尽";
    return "普通模式";
}

static void render_hud(const GameContext* ctx) {
    char buf[64];
    COLORREF main_txt = (ctx->theme == THEME_NIGHT) ? RGB(240, 244, 255) : RGB(44, 52, 70);
    COLORREF sub_txt  = (ctx->theme == THEME_NIGHT) ? RGB(170, 182, 210) : RGB(105, 116, 134);
    UiRect r_assist = ui_rect_hud_assist();
    UiRect r_theme  = ui_rect_hud_theme();
    UiRect r_sound  = ui_rect_hud_sound();
    UiRect r_pause  = ui_rect_hud_pause();

    /* 左上角：大号分数 + 模式徽章 + 连击提示 */
    snprintf(buf, sizeof(buf), "%d", ctx->score);
    set_ui_font(54, 1);
    settextcolor(main_txt);
    outtextxy(34, 20, buf);

    snprintf(buf, sizeof(buf), "%s  |  方块链表节点: %d", get_mode_name(ctx->mode), ctx->blocks.count);
    set_ui_font(16, 0);
    settextcolor(sub_txt);
    outtextxy(36, 78, buf);

    if (ctx->combo > 0) {
        snprintf(buf, sizeof(buf), "精准连击 x%d", ctx->combo);
        set_ui_font(20, 1);
        settextcolor(RGB(255, 180, 20));
        outtextxy(36, 102, buf);
    }

    /* 右上角快捷按钮栏 */
    if (ctx->mode == MODE_ZEN) {
        snprintf(buf, sizeof(buf), "[H]辅助线:无限");
    } else {
        snprintf(buf, sizeof(buf), "[H]辅助线 x%d", ctx->assist_charges);
    }
    draw_button(ctx, &r_assist, buf,
                ctx->assist_armed ? RGB(243, 156, 18) : RGB(64, 115, 158),
                RGB(255, 255, 255), ctx->assist_armed, 15);

    draw_button(ctx, &r_theme, (ctx->theme == THEME_NIGHT) ? "[T]日间" : "[T]夜间",
                RGB(87, 101, 116), RGB(255, 255, 255), 0, 15);

    draw_button(ctx, &r_sound, ctx->sound_enabled ? "[M]音效开" : "[M]静音",
                ctx->sound_enabled ? RGB(46, 134, 222) : RGB(130, 140, 155),
                RGB(255, 255, 255), 0, 15);

    draw_button(ctx, &r_pause, "[P]暂停", RGB(99, 110, 114), RGB(255, 255, 255), 0, 15);

    /* 底部操作提示条 */
    set_ui_font(15, 0);
    settextcolor(sub_txt);
    outtextxy(24, WIN_HEIGHT - 30,
              "操作：长按【鼠标左键】或【空格键】蓄力，松开起跳  |  按 H 开启落点辅助线  |  P/ESC 暂停并存档");
}

static void render_card_panel(const GameContext* ctx, int x1, int y1, int x2, int y2) {
    COLORREF card_bg  = (ctx->theme == THEME_NIGHT) ? RGB(28, 33, 58) : RGB(255, 255, 255);
    COLORREF card_bdr = (ctx->theme == THEME_NIGHT) ? RGB(78, 92, 148) : RGB(215, 222, 232);
    COLORREF sh_col   = (ctx->theme == THEME_NIGHT) ? RGB(10, 12, 26) : RGB(192, 200, 212);

    setfillcolor(sh_col);
    solidroundrect(x1 + 6, y1 + 8, x2 + 6, y2 + 8, 22, 22);
    setfillcolor(card_bg);
    setlinecolor(card_bdr);
    setlinestyle(PS_SOLID, 2);
    fillroundrect(x1, y1, x2, y2, 22, 22);
}

static void render_menu_scene(const GameContext* ctx) {
    COLORREF title_col = (ctx->theme == THEME_NIGHT) ? RGB(242, 246, 255) : RGB(44, 52, 74);
    COLORREF sub_col   = (ctx->theme == THEME_NIGHT) ? RGB(155, 170, 210) : RGB(112, 122, 140);
    UiRect r_title = { 240, 68, 720, 126 };
    UiRect r_sub   = { 220, 126, 740, 158 };
    UiRect r_m0 = ui_rect_menu_mode(0);
    UiRect r_m1 = ui_rect_menu_mode(1);
    UiRect r_m2 = ui_rect_menu_mode(2);
    UiRect r_start = ui_rect_menu_start();
    UiRect r_cont  = ui_rect_menu_continue();
    UiRect r_rank  = ui_rect_menu_rank();
    UiRect r_help  = ui_rect_menu_help();
    UiRect r_exit  = ui_rect_menu_exit();
    UiRect r_theme = ui_rect_hud_theme();
    UiRect r_sound = ui_rect_hud_sound();

    render_card_panel(ctx, 210, 58, 750, 594);

    draw_centered_text(&r_title, "跳 一 跳 · 伪 3D 版", title_col, 44, 1);
    draw_centered_text(&r_sub, "大一 C 语言课程设计  |  VS2022 + EasyX 纯 C 风格引擎", sub_col, 16, 0);

    /* 三模式选择切换胶囊 */
    draw_button(ctx, &r_m0, "普通模式", RGB(52, 152, 219), RGB(255, 255, 255), ctx->mode == MODE_NORMAL, 17);
    draw_button(ctx, &r_m1, "极速困难", RGB(231, 76, 60),  RGB(255, 255, 255), ctx->mode == MODE_HARD, 17);
    draw_button(ctx, &r_m2, "禅意无尽", RGB(26, 188, 156), RGB(255, 255, 255), ctx->mode == MODE_ZEN, 17);

    /* 主功能按钮 */
    draw_button(ctx, &r_start, "开始新游戏", RGB(64, 115, 158), RGB(255, 255, 255), 0, 22);
    draw_button(ctx, &r_cont,
                ctx->has_save_file ? "继续上次存档 (save.dat)" : "暂无本地存档",
                ctx->has_save_file ? RGB(39, 174, 96) : RGB(150, 158, 168),
                RGB(255, 255, 255), 0, 19);
    draw_button(ctx, &r_rank, "排行榜与 CSV 导出", RGB(142, 68, 173), RGB(255, 255, 255), 0, 19);
    draw_button(ctx, &r_help, "玩法说明", RGB(243, 156, 18), RGB(255, 255, 255), 0, 19);
    draw_button(ctx, &r_exit, "退出游戏", RGB(127, 140, 141), RGB(255, 255, 255), 0, 19);

    /* 右上角仍保留主题与静音切换 */
    draw_button(ctx, &r_theme, (ctx->theme == THEME_NIGHT) ? "[T]日间" : "[T]夜间",
                RGB(87, 101, 116), RGB(255, 255, 255), 0, 15);
    draw_button(ctx, &r_sound, ctx->sound_enabled ? "[M]音效开" : "[M]静音",
                ctx->sound_enabled ? RGB(46, 134, 222) : RGB(130, 140, 155),
                RGB(255, 255, 255), 0, 15);
}

static void render_pause_scene(const GameContext* ctx) {
    COLORREF title_col = (ctx->theme == THEME_NIGHT) ? RGB(242, 246, 255) : RGB(44, 52, 74);
    UiRect r_title = { 300, 162, 660, 210 };
    UiRect r_res = ui_rect_pause_resume();
    UiRect r_rst = ui_rect_pause_restart();
    UiRect r_sav = ui_rect_pause_save_exit();

    render_card_panel(ctx, 290, 145, 670, 475);
    draw_centered_text(&r_title, "游 戏 已 暂 停", title_col, 32, 1);

    draw_button(ctx, &r_res, "继续游戏 (ESC)", RGB(46, 134, 222), RGB(255, 255, 255), 0, 20);
    draw_button(ctx, &r_rst, "重新开始本局", RGB(243, 156, 18), RGB(255, 255, 255), 0, 20);
    draw_button(ctx, &r_sav, "保存进度并返回主菜单", RGB(39, 174, 96), RGB(255, 255, 255), 0, 20);
}

static void render_gameover_scene(const GameContext* ctx) {
    COLORREF title_col = (ctx->theme == THEME_NIGHT) ? RGB(242, 246, 255) : RGB(44, 52, 74);
    COLORREF sub_col   = (ctx->theme == THEME_NIGHT) ? RGB(170, 184, 218) : RGB(96, 108, 126);
    char buf[96];
    UiRect r_title = { 270, 132, 690, 180 };
    UiRect r_score = { 270, 185, 690, 250 };
    UiRect r_stat  = { 270, 252, 690, 286 };
    UiRect r_rec   = { 270, 288, 690, 318 };
    UiRect r_sub   = ui_rect_over_submit();
    UiRect r_again = ui_rect_over_again();
    UiRect r_menu  = ui_rect_over_menu();

    render_card_panel(ctx, 250, 115, 710, 525);
    draw_centered_text(&r_title, "本 局 结 束", title_col, 34, 1);

    snprintf(buf, sizeof(buf), "%d 分", ctx->score);
    draw_centered_text(&r_score, buf, RGB(231, 76, 60), 48, 1);

    snprintf(buf, sizeof(buf), "模式：%s  |  跳跃：%d 步  |  最高连击：x%d",
             get_mode_name(ctx->mode), ctx->jump_count, ctx->max_combo);
    draw_centered_text(&r_stat, buf, sub_col, 17, 0);

    if (ctx->is_new_record) {
        draw_centered_text(&r_rec, "★ 恭喜打破该模式历史最高纪录！ ★", RGB(243, 156, 18), 18, 1);
    }

    draw_button(ctx, &r_sub,
                ctx->score_submitted ? "已录入排行榜（点击查看）" : "输入昵称录入排行榜",
                ctx->score_submitted ? RGB(142, 68, 173) : RGB(39, 174, 96),
                RGB(255, 255, 255), 0, 19);
    draw_button(ctx, &r_again, "再来一局", RGB(52, 152, 219), RGB(255, 255, 255), 0, 20);
    draw_button(ctx, &r_menu,  "返回主菜单", RGB(127, 140, 141), RGB(255, 255, 255), 0, 20);
}

/* 排行榜匹配判定（模式筛选 + 昵称子串模糊匹配） */
static int rank_matches_filter(const GameContext* ctx, const RankNode* node) {
    if (ctx->rank_filter_mode >= 0 && (int)node->mode != ctx->rank_filter_mode) {
        return 0;
    }
    if (ctx->rank_search[0] != '\0' && strstr(node->name, ctx->rank_search) == NULL) {
        return 0;
    }
    return 1;
}

static void render_rank_scene(const GameContext* ctx) {
    COLORREF title_col = (ctx->theme == THEME_NIGHT) ? RGB(242, 246, 255) : RGB(44, 52, 74);
    COLORREF text_col  = (ctx->theme == THEME_NIGHT) ? RGB(220, 228, 246) : RGB(56, 66, 84);
    COLORREF row_alt   = (ctx->theme == THEME_NIGHT) ? RGB(36, 42, 72) : RGB(244, 247, 252);
    UiRect r_title = { 120, 56, 840, 102 };
    UiRect r_f_all = ui_rect_rank_filter(-1);
    UiRect r_f_nor = ui_rect_rank_filter(0);
    UiRect r_f_hrd = ui_rect_rank_filter(1);
    UiRect r_find  = ui_rect_rank_search();
    UiRect r_csv   = ui_rect_rank_export();
    UiRect r_back  = ui_rect_rank_back();
    const RankNode* p;
    int shown = 0;
    int row_y = 216;
    char buf[128];

    render_card_panel(ctx, 88, 44, 872, 596);
    draw_centered_text(&r_title, "荣 誉 排 行 榜", title_col, 32, 1);

    /* 筛选与操作工具栏 */
    draw_button(ctx, &r_f_all, "全部模式", RGB(74, 105, 189), RGB(255, 255, 255), ctx->rank_filter_mode == -1, 15);
    draw_button(ctx, &r_f_nor, "普通模式", RGB(52, 152, 219), RGB(255, 255, 255), ctx->rank_filter_mode == 0, 15);
    draw_button(ctx, &r_f_hrd, "极速困难", RGB(231, 76, 60),  RGB(255, 255, 255), ctx->rank_filter_mode == 1, 15);
    draw_button(ctx, &r_find,  ctx->rank_search[0] ? "清除搜索" : "按昵称查找",
                RGB(243, 156, 18), RGB(255, 255, 255), ctx->rank_search[0] != '\0', 15);
    draw_button(ctx, &r_csv,   "导出 rank.csv", RGB(39, 174, 96), RGB(255, 255, 255), 0, 15);

    /* 当前搜索提示 */
    if (ctx->rank_search[0] != '\0') {
        snprintf(buf, sizeof(buf), "当前检索关键字：“%s”", ctx->rank_search);
        set_ui_font(15, 0);
        settextcolor(RGB(243, 156, 18));
        outtextxy(126, 158, buf);
    }

    /* 表头 */
    setfillcolor((ctx->theme == THEME_NIGHT) ? RGB(48, 56, 94) : RGB(228, 235, 246));
    solidroundrect(118, 180, 842, 212, 8, 8);
    set_ui_font(16, 1);
    settextcolor(title_col);
    outtextxy(134, 188, "排名");
    outtextxy(204, 188, "玩家昵称");
    outtextxy(400, 188, "得分");
    outtextxy(486, 188, "最高连击");
    outtextxy(586, 188, "模式");
    outtextxy(696, 188, "记录时间");

    /* 列表内容（最多显示前 9 条匹配记录） */
    set_ui_font(16, 0);
    p = ctx->ranks.head;
    while (p != NULL && shown < 9) {
        if (rank_matches_filter(ctx, p)) {
            if (shown % 2 == 1) {
                setfillcolor(row_alt);
                solidrectangle(118, row_y, 842, row_y + 32);
            }
            settextcolor(shown < 3 ? RGB(243, 156, 18) : text_col);
            snprintf(buf, sizeof(buf), "#%d", shown + 1);
            outtextxy(138, row_y + 7, buf);

            settextcolor(text_col);
            outtextxy(204, row_y + 7, p->name);

            snprintf(buf, sizeof(buf), "%d", p->score);
            outtextxy(404, row_y + 7, buf);

            snprintf(buf, sizeof(buf), "x%d", p->max_combo);
            outtextxy(504, row_y + 7, buf);

            outtextxy(586, row_y + 7, get_mode_name(p->mode));
            outtextxy(696, row_y + 7, p->date);

            row_y += 33;
            shown++;
        }
        p = p->next;
    }

    if (shown == 0) {
        UiRect r_empty = { 120, 290, 840, 350 };
        draw_centered_text(&r_empty, "暂无符合条件的记录，快去挑战一局吧！", text_col, 20, 0);
    }

    draw_button(ctx, &r_back, "返回主菜单", RGB(127, 140, 141), RGB(255, 255, 255), 0, 18);
}

static void render_help_scene(const GameContext* ctx) {
    COLORREF title_col = (ctx->theme == THEME_NIGHT) ? RGB(242, 246, 255) : RGB(44, 52, 74);
    COLORREF body_col  = (ctx->theme == THEME_NIGHT) ? RGB(214, 224, 245) : RGB(62, 72, 90);
    UiRect r_title = { 140, 58, 820, 108 };
    UiRect r_back  = ui_rect_help_back();
    static const char* lines[10] = {
        "1. 核心操作：长按【鼠标左键】或【空格键】蓄力，观察棋子下压与聚气粒子，松手起跳。",
        "2. 精准连击：落入目标方块中心白点附近，触发连续加倍得分（+2/+4/+6…）与升调音阶。",
        "3. 落点辅助线：按【H】键或点右上角按钮开启，蓄力时显示精确抛物线与落点光圈。",
        "   （普通模式初始 3 次、困难模式 1 次，每达成 3 次精准连击自动奖励 +1 次！）",
        "4. 三种彩蛋方块：魔方（停留 2 秒 +10）、音乐盒（+15）、便利店（+20）。",
        "5. 动态机关方块：青色带箭头块会沿轴往复移动；橙色【限时】块踩上后倒计时坍塌。",
        "6. 三种游戏模式：普通梯度递增 | 极速困难得分 x1.5 | 禅意无尽踩空自动复位练手。",
        "7. 存档与排行榜：按【P】或【ESC】暂停可保存当前完整方块链表到 save.dat 下次续玩；",
        "   排行榜支持按模式筛选、按昵称模糊检索，以及一键导出可用 Excel 打开的 rank.csv。",
        "8. 快捷键速查：【H】辅助线  【T】昼夜主题切换  【M】静音开关  【P/ESC】暂停。"
    };
    int i;

    render_card_panel(ctx, 100, 44, 860, 596);
    draw_centered_text(&r_title, "玩 法 与 功 能 说 明", title_col, 32, 1);

    set_ui_font(17, 0);
    settextcolor(body_col);
    for (i = 0; i < 10; i++) {
        outtextxy(138, 128 + i * 38, lines[i]);
    }

    draw_button(ctx, &r_back, "返回主菜单", RGB(52, 152, 219), RGB(255, 255, 255), 0, 19);
}

/* 顶部居中半秒~2秒短暂 Toast 提示 */
static void render_toast(const GameContext* ctx) {
    int tw, x1, x2;
    if (ctx->toast_timer <= 0.0 || ctx->toast_text[0] == '\0') return;

    set_ui_font(17, 1);
    tw = textwidth(ctx->toast_text);
    x1 = (WIN_WIDTH - tw) / 2 - 22;
    x2 = (WIN_WIDTH + tw) / 2 + 22;

    setfillcolor(RGB(34, 42, 60));
    setlinecolor(RGB(255, 206, 68));
    setlinestyle(PS_SOLID, 2);
    fillroundrect(x1, 18, x2, 54, 16, 16);

    settextcolor(RGB(255, 240, 170));
    outtextxy(x1 + 22, 27, ctx->toast_text);
}

void render_frame(const GameContext* ctx) {
    setbkmode(TRANSPARENT);
    render_background(ctx);
    render_world(ctx);

    if (ctx->scene == SCENE_PLAYING) {
        render_hud(ctx);
    } else if (ctx->scene == SCENE_MENU) {
        render_menu_scene(ctx);
    } else if (ctx->scene == SCENE_PAUSED) {
        render_hud(ctx);
        render_pause_scene(ctx);
    } else if (ctx->scene == SCENE_GAMEOVER) {
        render_hud(ctx);
        render_gameover_scene(ctx);
    } else if (ctx->scene == SCENE_RANK) {
        render_rank_scene(ctx);
    } else if (ctx->scene == SCENE_HELP) {
        render_help_scene(ctx);
    }

    render_toast(ctx);
}
