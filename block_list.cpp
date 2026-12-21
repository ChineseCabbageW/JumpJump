/* ============================================================================
 * block_list.cpp —— 动态平台单向链表管理实现（纯 C 风格）
 * ============================================================================ */

#include "block_list.h"
#include "audio.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* 区间 [min_val, max_val] 均匀随机浮点数 */
static double rand_range(double min_val, double max_val) {
    double r = (double)rand() / (double)RAND_MAX;
    return min_val + r * (max_val - min_val);
}

void block_list_init(BlockList* list) {
    if (list == NULL) return;
    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
    list->next_id = 1;
}

void block_list_clear(BlockList* list) {
    BlockNode* p;
    BlockNode* next_node;
    if (list == NULL) return;

    p = list->head;
    while (p != NULL) {
        next_node = p->next;
        free(p);
        p = next_node;
    }
    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
    list->next_id = 1;
}

BlockNode* block_create_node(int id, double x, double y, double radius,
                             BlockShape shape, BlockKind kind,
                             int dir_from_prev, int color_idx) {
    BlockNode* node = (BlockNode*)malloc(sizeof(BlockNode));
    if (node == NULL) {
        return NULL;
    }
    memset(node, 0, sizeof(BlockNode));
    node->id = id;
    node->base_x = x;
    node->base_y = y;
    node->x = x;
    node->y = y;
    node->z_offset = 0.0;
    node->radius = radius;
    node->height = BLOCK_DEFAULT_H;
    node->shape = shape;
    node->kind = kind;
    node->dir_from_prev = dir_from_prev;
    node->color_idx = color_idx;
    node->next = NULL;
    return node;
}

void block_list_push_back(BlockList* list, BlockNode* node) {
    if (list == NULL || node == NULL) return;
    node->next = NULL;
    if (list->head == NULL) {
        list->head = node;
        list->tail = node;
    } else {
        list->tail->next = node;
        list->tail = node;
    }
    list->count++;
}

void block_list_trim_old(BlockList* list, const BlockNode* cur_block) {
    /* 始终保留当前所在方块前最多 3 个历史方块用于画面层次感，其余从链头释放 */
    int before_cur = 0;
    BlockNode* p;
    if (list == NULL || cur_block == NULL) return;

    p = list->head;
    while (p != NULL && p != cur_block) {
        before_cur++;
        p = p->next;
    }

    while (list->count > MAX_BLOCKS_KEEP || before_cur > 3) {
        BlockNode* old_head = list->head;
        if (old_head == NULL || old_head == cur_block) {
            break;
        }
        list->head = old_head->next;
        if (list->head == NULL) {
            list->tail = NULL;
        }
        free(old_head);
        list->count--;
        before_cur--;
    }
}

BlockNode* block_list_find_by_id(const BlockList* list, int id) {
    BlockNode* p;
    if (list == NULL) return NULL;
    p = list->head;
    while (p != NULL) {
        if (p->id == id) {
            return p;
        }
        p = p->next;
    }
    return NULL;
}

void block_list_setup_initial(GameContext* ctx) {
    BlockNode* first;
    BlockNode* second;
    double init_radius = (ctx->mode == MODE_HARD) ? 46.0 : 54.0;

    block_list_clear(&ctx->blocks);

    /* 第 1 个出生方块：位于世界原点 */
    first = block_create_node(ctx->blocks.next_id++, 0.0, 0.0, init_radius,
                              SHAPE_CUBOID, KIND_NORMAL, 0, rand() % 6);
    block_list_push_back(&ctx->blocks, first);

    ctx->cur_block = first;
    second = block_list_spawn_next(ctx);
    ctx->next_block = second;

    /* 棋子放置在第一个方块正中心 */
    memset(&ctx->player, 0, sizeof(Player));
    ctx->player.x = first->x;
    ctx->player.y = first->y;
    ctx->player.z = 0.0;
    ctx->player.scale_z = 1.0;
    ctx->player.state = PSTATE_IDLE;

    /* 初始化镜头焦点位于前两块中点 */
    ctx->cam_target_x = (first->x + second->x) * 0.5;
    ctx->cam_target_y = (first->y + second->y) * 0.5;
    ctx->cam_x = ctx->cam_target_x;
    ctx->cam_y = ctx->cam_target_y;
}

BlockNode* block_list_spawn_next(GameContext* ctx) {
    BlockNode* prev = ctx->blocks.tail;
    BlockNode* node;
    double diff_t;       /* 难度系数 [0.0, 1.0] */
    double min_r, max_r, radius;
    double min_gap, max_gap, gap;
    int dir;
    double nx, ny;
    BlockShape shape;
    BlockKind kind = KIND_NORMAL;
    int roll;

    if (prev == NULL) return NULL;

    /* 1. 根据当前分数与模式计算难度梯度 */
    if (ctx->mode == MODE_HARD) {
        diff_t = 0.45 + (double)ctx->score / 120.0;
    } else if (ctx->mode == MODE_ZEN) {
        diff_t = (double)ctx->score / 180.0;
    } else {
        diff_t = (double)ctx->score / 100.0;
    }
    if (diff_t > 1.0) diff_t = 1.0;

    /* 2. 动态缩放方块半径（随难度减小，但保证可玩下限） */
    if (ctx->mode == MODE_HARD) {
        min_r = 30.0 - 5.0 * diff_t;
        max_r = 44.0 - 8.0 * diff_t;
    } else {
        min_r = 36.0 - 8.0 * diff_t;
        max_r = 54.0 - 14.0 * diff_t;
    }
    radius = rand_range(min_r, max_r);

    /* 3. 计算与前一方块的安全中心距（预留前一方块移动振幅防穿模） */
    min_gap = prev->radius + prev->move_amp + radius + 58.0;
    max_gap = prev->radius + prev->move_amp + radius + 165.0 + 45.0 * diff_t;
    if (max_gap > 360.0) max_gap = 360.0;
    if (min_gap > max_gap - 20.0) min_gap = max_gap - 20.0;
    gap = rand_range(min_gap, max_gap);

    /* 4. 随机选择向右上 (+X) 或左上 (+Y) 生成（第一步默认 +X 视觉更舒适） */
    if (ctx->blocks.count <= 1) {
        dir = 0;
    } else {
        dir = rand() % 2;
    }

    /* 注意：基于前一方块的基准位置生成，避免移动方块瞬时偏移破坏间距 */
    nx = prev->base_x + (dir == 0 ? gap : 0.0);
    ny = prev->base_y + (dir == 1 ? gap : 0.0);

    /* 5. 按模式与分数段决定方块功能类型 */
    roll = rand() % 100;
    if (ctx->blocks.count >= 2) {
        if (ctx->mode == MODE_ZEN) {
            /* 禅意模式：无限时坍塌，保留彩蛋与少量移动方块增加趣味 */
            if (roll < 20) {
                kind = (BlockKind)(KIND_BONUS_CUBE + (rand() % 3));
            } else if (ctx->score >= 15 && roll < 32) {
                kind = KIND_MOVING;
            }
        } else if (ctx->mode == MODE_HARD) {
            /* 极速困难：开局即高频出现移动与限时方块 */
            if (roll < 18) {
                kind = (BlockKind)(KIND_BONUS_CUBE + (rand() % 3));
            } else if (roll < 44) {
                kind = KIND_MOVING;
            } else if (roll < 68) {
                kind = KIND_TIMED;
            }
        } else {
            /* 普通模式：10 分解锁移动方块，20 分解锁限时方块 */
            if (roll < 18) {
                kind = (BlockKind)(KIND_BONUS_CUBE + (rand() % 3));
            } else if (ctx->score >= 10 && roll < 34) {
                kind = KIND_MOVING;
            } else if (ctx->score >= 20 && roll < 48) {
                kind = KIND_TIMED;
            }
        }
    }

    /* 6. 决定几何形状（彩蛋魔方/便利店固定长方体，音乐盒固定圆柱体） */
    if (kind == KIND_BONUS_CUBE || kind == KIND_BONUS_SHOP) {
        shape = SHAPE_CUBOID;
        if (radius < 42.0) radius = 42.0; /* 彩蛋方块稍大以便清晰绘制纹样 */
    } else if (kind == KIND_BONUS_MUSIC) {
        shape = SHAPE_CYLINDER;
        if (radius < 42.0) radius = 42.0;
    } else {
        shape = (rand() % 100 < 35) ? SHAPE_CYLINDER : SHAPE_CUBOID;
    }

    node = block_create_node(ctx->blocks.next_id++, nx, ny, radius,
                             shape, kind, dir, rand() % 6);
    if (node == NULL) return NULL;

    /* 7. 配置机关方块专属参数 */
    if (kind == KIND_MOVING) {
        /* 严格限制往复振幅，确保任何时刻都不与前一方块碰撞穿模 */
        double safe_margin = gap - prev->radius - radius - 18.0;
        double max_amp = safe_margin * 0.38;
        if (max_amp > 42.0) max_amp = 42.0;
        if (max_amp < 14.0) {
            /* 若间距过紧则自动降级为普通方块，防止异常 */
            node->kind = KIND_NORMAL;
        } else {
            node->move_amp = rand_range(max_amp * 0.65, max_amp);
            node->move_speed = (ctx->mode == MODE_HARD)
                               ? rand_range(2.2, 3.1)
                               : rand_range(1.4, 2.2);
            node->move_phase = rand_range(0.0, 2.0 * JUMP_PI);
        }
    } else if (kind == KIND_TIMED) {
        node->life_limit = (ctx->mode == MODE_HARD) ? TIMED_LIFE_HARD : TIMED_LIFE_NORMAL;
        node->timer_active = 0;
        node->collapsed = 0;
    }

    block_list_push_back(&ctx->blocks, node);
    return node;
}

void block_list_update(GameContext* ctx, double dt) {
    BlockNode* p;
    if (ctx == NULL) return;

    p = ctx->blocks.head;
    while (p != NULL) {
        /* 1. 蓄力下压后的弹性回弹（未坍塌且未蓄力时平滑归零） */
        if (!p->collapsed && !(p == ctx->cur_block && ctx->player.state == PSTATE_CHARGING)) {
            if (fabs(p->z_offset) > 0.05) {
                p->z_offset *= pow(0.02, dt); /* 平滑阻尼回弹 */
                if (fabs(p->z_offset) < 0.1) p->z_offset = 0.0;
            }
        }

        /* 2. 移动方块：沿跳跃轴做简谐运动，并带动站立在上面的棋子 */
        if (p->kind == KIND_MOVING && !p->collapsed) {
            double old_x = p->x;
            double old_y = p->y;
            double offset;

            p->move_phase += p->move_speed * dt;
            if (p->move_phase > 2.0 * JUMP_PI) {
                p->move_phase -= 2.0 * JUMP_PI;
            }
            offset = p->move_amp * sin(p->move_phase);
            p->x = p->base_x + (p->dir_from_prev == 0 ? offset : 0.0);
            p->y = p->base_y + (p->dir_from_prev == 1 ? offset : 0.0);

            /* 若玩家正站在或蓄力在此移动方块上，同步位移 */
            if (p == ctx->cur_block &&
                (ctx->player.state == PSTATE_IDLE || ctx->player.state == PSTATE_CHARGING)) {
                ctx->player.x += (p->x - old_x);
                ctx->player.y += (p->y - old_y);
            }
        }

        /* 3. 限时坍塌方块：玩家落上后倒计时，归零触发坍塌与坠落 */
        if (p->kind == KIND_TIMED && p->timer_active) {
            if (!p->collapsed) {
                p->stay_timer += dt;
                if (p->stay_timer >= p->life_limit) {
                    p->collapsed = 1;
                    /* 若玩家仍站在这个方块上未起跳，则随之坠落 */
                    if (p == ctx->cur_block &&
                        (ctx->player.state == PSTATE_IDLE || ctx->player.state == PSTATE_CHARGING)) {
                        ctx->player.state = PSTATE_FALL_VOID;
                        ctx->player.scale_z = 1.0;
                        ctx->player.fall_vz = -80.0;
                        ctx->player.fall_timer = 0.0;
                        ctx->mouse_charging = 0;
                        ctx->space_charging = 0;
                        audio_play(SFX_FAIL, ctx->sound_enabled);
                    }
                }
            } else {
                /* 坍塌后方块快速向下坠落 */
                p->z_offset -= 520.0 * dt;
            }
        }

        p = p->next;
    }
}
