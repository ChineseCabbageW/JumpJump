/* ============================================================================
 * physics.cpp —— 等轴测投影、抛物线物理、碰撞判定与特效更新实现
 * ============================================================================ */

#include "physics.h"
#include "audio.h"
#include "block_list.h"
#include "storage.h"
#include <graphics.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double rand_unit(void) {
    return (double)rand() / (double)RAND_MAX;
}

void iso_world_to_screen(const GameContext* ctx, double wx, double wy, double wz,
                         double* out_sx, double* out_sy) {
    double dx = wx - ctx->cam_x;
    double dy = wy - ctx->cam_y;
    *out_sx = SCREEN_ORIGIN_X + (dx - dy) * ISO_COS30;
    *out_sy = SCREEN_ORIGIN_Y - (dx + dy) * ISO_SIN30 - wz;
}

void physics_show_toast(GameContext* ctx, const char* text, double duration) {
    if (ctx == NULL || text == NULL) return;
    strncpy(ctx->toast_text, text, sizeof(ctx->toast_text) - 1);
    ctx->toast_text[sizeof(ctx->toast_text) - 1] = '\0';
    ctx->toast_timer = duration;
}

void physics_spawn_particles(GameContext* ctx, double wx, double wy, double wz,
                             int count, unsigned long color, double speed) {
    int spawned = 0;
    int i;
    for (i = 0; i < MAX_PARTICLES && spawned < count; i++) {
        if (!ctx->particles[i].active) {
            double angle = rand_unit() * 2.0 * JUMP_PI;
            double spd = speed * (0.45 + 0.75 * rand_unit());
            ctx->particles[i].active = 1;
            ctx->particles[i].x = wx;
            ctx->particles[i].y = wy;
            ctx->particles[i].z = wz;
            ctx->particles[i].vx = cos(angle) * spd;
            ctx->particles[i].vy = sin(angle) * spd;
            ctx->particles[i].vz = speed * (0.7 + 0.9 * rand_unit());
            ctx->particles[i].max_life = 0.38 + 0.35 * rand_unit();
            ctx->particles[i].life = ctx->particles[i].max_life;
            ctx->particles[i].size = 2 + (rand() % 4);
            ctx->particles[i].color = color;
            spawned++;
        }
    }
}

void physics_spawn_float_text(GameContext* ctx, double wx, double wy, double wz,
                              const char* text, unsigned long color) {
    int i;
    for (i = 0; i < MAX_FLOAT_TEXTS; i++) {
        if (!ctx->float_texts[i].active) {
            ctx->float_texts[i].active = 1;
            ctx->float_texts[i].x = wx;
            ctx->float_texts[i].y = wy;
            ctx->float_texts[i].z = wz;
            ctx->float_texts[i].max_life = 1.05;
            ctx->float_texts[i].life = 1.05;
            strncpy(ctx->float_texts[i].text, text, sizeof(ctx->float_texts[i].text) - 1);
            ctx->float_texts[i].text[sizeof(ctx->float_texts[i].text) - 1] = '\0';
            ctx->float_texts[i].color = color;
            return;
        }
    }
}

static void spawn_ripple(GameContext* ctx, double wx, double wy, double max_r, unsigned long color) {
    ctx->ripple.active = 1;
    ctx->ripple.x = wx;
    ctx->ripple.y = wy;
    ctx->ripple.radius = 6.0;
    ctx->ripple.max_radius = max_r;
    ctx->ripple.max_life = 0.55;
    ctx->ripple.life = 0.55;
    ctx->ripple.color = color;
}

void physics_start_new_game(GameContext* ctx, GameMode mode) {
    ctx->mode = mode;
    ctx->scene = SCENE_PLAYING;
    ctx->score = 0;
    ctx->combo = 0;
    ctx->max_combo = 0;
    ctx->jump_count = 0;
    ctx->score_submitted = 0;
    ctx->is_new_record = 0;
    ctx->mouse_charging = 0;
    ctx->space_charging = 0;
    ctx->charge_sfx_timer = 0.0;

    if (mode == MODE_HARD) {
        ctx->assist_charges = 1;
        ctx->assist_armed = 0;
    } else if (mode == MODE_ZEN) {
        ctx->assist_charges = 99; /* 禅意模式无限次使用 */
        ctx->assist_armed = 0;
    } else {
        ctx->assist_charges = 3;
        ctx->assist_armed = 0;
    }

    memset(ctx->particles, 0, sizeof(ctx->particles));
    memset(ctx->float_texts, 0, sizeof(ctx->float_texts));
    memset(&ctx->ripple, 0, sizeof(ctx->ripple));

    block_list_setup_initial(ctx);
}

void physics_compute_jump_dir(const GameContext* ctx, double* out_dx, double* out_dy) {
    double dx = 1.0;
    double dy = 0.0;
    double len;

    if (ctx->next_block != NULL) {
        /* 瞄准目标方块的基准中心，确保即使面对移动方块方向也稳定在连线上 */
        dx = ctx->next_block->base_x - ctx->player.x;
        dy = ctx->next_block->base_y - ctx->player.y;
        len = sqrt(dx * dx + dy * dy);
        if (len > 1e-4) {
            dx /= len;
            dy /= len;
        } else {
            dx = (ctx->next_block->dir_from_prev == 0) ? 1.0 : 0.0;
            dy = (ctx->next_block->dir_from_prev == 1) ? 1.0 : 0.0;
        }
    }
    *out_dx = dx;
    *out_dy = dy;
}

void physics_predict_point(const GameContext* ctx, double u,
                           double* out_x, double* out_y, double* out_z) {
    double dx, dy;
    double dist = ctx->player.charge_t * CHARGE_TO_DIST;
    physics_compute_jump_dir(ctx, &dx, &dy);
    *out_x = ctx->player.x + dx * dist * u;
    *out_y = ctx->player.y + dy * dist * u;
    *out_z = 4.0 * JUMP_ARC_HEIGHT * u * (1.0 - u);
}

void physics_toggle_assist(GameContext* ctx) {
    if (ctx->scene != SCENE_PLAYING) return;
    if (ctx->player.state != PSTATE_IDLE && ctx->player.state != PSTATE_CHARGING) return;

    if (ctx->assist_armed) {
        ctx->assist_armed = 0;
        audio_play(SFX_CLICK, ctx->sound_enabled);
        physics_show_toast(ctx, "已关闭本跳落点辅助线", 1.2);
        return;
    }

    if (ctx->mode == MODE_ZEN || ctx->assist_charges > 0) {
        ctx->assist_armed = 1;
        audio_play(SFX_CLICK, ctx->sound_enabled);
        physics_show_toast(ctx, "落点辅助线已激活：长按蓄力即可预览落点", 1.8);
    } else {
        audio_play(SFX_FAIL, ctx->sound_enabled);
        physics_show_toast(ctx, "辅助线已用完！达成 3 次精准连击可获得 +1 道具", 2.0);
    }
}

void physics_begin_charge(GameContext* ctx) {
    if (ctx->scene != SCENE_PLAYING) return;
    if (ctx->player.state != PSTATE_IDLE) return;

    ctx->player.state = PSTATE_CHARGING;
    ctx->player.charge_t = 0.0;
    ctx->charge_sfx_timer = 0.0;
    audio_play_charge_tick(0.0, ctx->sound_enabled);
}

void physics_release_jump(GameContext* ctx) {
    double dx, dy;
    if (ctx->scene != SCENE_PLAYING) return;
    if (ctx->player.state != PSTATE_CHARGING) return;

    /* 极短误触（< 0.04s）直接取消蓄力，避免原地乱跳 */
    if (ctx->player.charge_t < 0.04) {
        ctx->player.state = PSTATE_IDLE;
        ctx->player.charge_t = 0.0;
        ctx->player.scale_z = 1.0;
        return;
    }

    physics_compute_jump_dir(ctx, &dx, &dy);
    ctx->player.start_x = ctx->player.x;
    ctx->player.start_y = ctx->player.y;
    ctx->player.dir_x = dx;
    ctx->player.dir_y = dy;
    ctx->player.jump_dist = ctx->player.charge_t * CHARGE_TO_DIST;
    ctx->player.jump_t = 0.0;
    ctx->player.scale_z = 1.0;
    ctx->player.tilt_angle = 0.0;
    ctx->player.state = PSTATE_JUMPING;

    /* 若本跳使用了落点辅助线，起跳后正式消耗 1 次道具 */
    if (ctx->assist_armed) {
        if (ctx->mode != MODE_ZEN && ctx->assist_charges > 0) {
            ctx->assist_charges--;
        }
        ctx->assist_armed = 0;
    }

    audio_play(SFX_JUMP, ctx->sound_enabled);
}

/* 计算点 (px, py) 相对于方块 b 的归一化偏心距离（<=1.0 表示在顶面内） */
static double calc_norm_dist(double px, double py, const BlockNode* b) {
    double dx, dy;
    if (b == NULL || b->collapsed || b->radius <= 1e-4) {
        return 999.0;
    }
    dx = px - b->x;
    dy = py - b->y;
    if (b->shape == SHAPE_CYLINDER) {
        return sqrt(dx * dx + dy * dy) / b->radius;
    } else {
        double ax = fabs(dx);
        double ay = fabs(dy);
        return (ax > ay ? ax : ay) / b->radius;
    }
}

/* 按游戏模式缩放加分（困难模式 x1.5 向上取整） */
static int apply_mode_score(GameMode mode, int base_pts) {
    if (mode == MODE_HARD) {
        return (base_pts * 3 + 1) / 2;
    }
    return base_pts;
}

/* 处理落地瞬间判定与后续事件 */
static void resolve_landing(GameContext* ctx) {
    double d_next = calc_norm_dist(ctx->player.x, ctx->player.y, ctx->next_block);
    double d_cur  = calc_norm_dist(ctx->player.x, ctx->player.y, ctx->cur_block);
    JumpResult res;
    char buf[48];

    if (d_next <= CENTER_HIT_RATIO) {
        res = LAND_CENTER;
    } else if (d_next <= SAFE_LAND_RATIO) {
        res = LAND_NEXT;
    } else if (d_next <= EDGE_SLIP_RATIO) {
        res = FALL_EDGE_NEXT;
    } else if (d_cur <= SAFE_LAND_RATIO) {
        res = LAND_SELF;
    } else if (d_cur <= EDGE_SLIP_RATIO) {
        res = FALL_EDGE_SELF;
    } else {
        res = FALL_VOID;
    }

    if (res == LAND_CENTER || res == LAND_NEXT) {
        int add_pts;
        BlockNode* landed = ctx->next_block;

        ctx->player.z = 0.0;
        ctx->player.tilt_angle = 0.0;
        ctx->player.state = PSTATE_IDLE;
        ctx->jump_count++;

        /* 切换当前方块并激活落地缓冲与机关状态 */
        ctx->cur_block = landed;
        landed->z_offset = -7.0; /* 落地微沉回弹动效 */
        landed->stay_timer = 0.0;
        if (landed->kind == KIND_TIMED) {
            landed->timer_active = 1;
        }

        if (res == LAND_CENTER) {
            ctx->combo++;
            if (ctx->combo > ctx->max_combo) {
                ctx->max_combo = ctx->combo;
            }
            add_pts = apply_mode_score(ctx->mode, 2 * ctx->combo);
            ctx->score += add_pts;

            /* 每达成 3 次连击奖励 +1 辅助线道具（非禅意模式） */
            if (ctx->mode != MODE_ZEN && ctx->combo % 3 == 0) {
                ctx->assist_charges++;
                physics_show_toast(ctx, "精准 3 连击达成！奖励「落点辅助线」+1", 2.2);
            }

            snprintf(buf, sizeof(buf), "+%d 中心连击x%d!", add_pts, ctx->combo);
            physics_spawn_float_text(ctx, ctx->player.x, ctx->player.y, 48.0,
                                     buf, RGB(255, 196, 36));
            physics_spawn_particles(ctx, ctx->player.x, ctx->player.y, 4.0,
                                    20, RGB(255, 215, 64), 130.0);
            spawn_ripple(ctx, landed->x, landed->y, landed->radius * 1.25, RGB(255, 206, 68));
            audio_play_combo(ctx->combo, ctx->sound_enabled);
        } else {
            ctx->combo = 0;
            add_pts = apply_mode_score(ctx->mode, 1);
            ctx->score += add_pts;

            snprintf(buf, sizeof(buf), "+%d", add_pts);
            physics_spawn_float_text(ctx, ctx->player.x, ctx->player.y, 44.0,
                                     buf, ctx->theme == THEME_NIGHT ? RGB(130, 230, 255) : RGB(46, 134, 222));
            physics_spawn_particles(ctx, ctx->player.x, ctx->player.y, 2.0,
                                    10, RGB(230, 240, 255), 85.0);
            audio_play(SFX_LAND, ctx->sound_enabled);
        }

        /* 链表尾部生成下一跳新方块，并从头部释放滚出视野的旧方块 */
        ctx->next_block = block_list_spawn_next(ctx);
        block_list_trim_old(&ctx->blocks, ctx->cur_block);

        /* 更新镜头跟踪目标 */
        if (ctx->cur_block != NULL && ctx->next_block != NULL) {
            ctx->cam_target_x = (ctx->cur_block->base_x + ctx->next_block->base_x) * 0.5;
            ctx->cam_target_y = (ctx->cur_block->base_y + ctx->next_block->base_y) * 0.5;
        }
    } else if (res == LAND_SELF) {
        /* 落在原方块上，保持原地不加分 */
        ctx->player.z = 0.0;
        ctx->player.tilt_angle = 0.0;
        ctx->player.state = PSTATE_IDLE;
        if (ctx->cur_block != NULL) {
            ctx->cur_block->z_offset = -4.0;
        }
        audio_play(SFX_LAND, ctx->sound_enabled);
    } else if (res == FALL_EDGE_NEXT || res == FALL_EDGE_SELF) {
        /* 踩滑边缘：确定朝向目标边缘外的侧翻方向 */
        const BlockNode* ref = (res == FALL_EDGE_NEXT) ? ctx->next_block : ctx->cur_block;
        double vx = (ref != NULL) ? (ctx->player.x - ref->x) : ctx->player.dir_x;
        double vy = (ref != NULL) ? (ctx->player.y - ref->y) : ctx->player.dir_y;
        double len = sqrt(vx * vx + vy * vy);
        if (len > 1e-4) {
            vx /= len;
            vy /= len;
        }
        ctx->player.state = PSTATE_FALL_EDGE;
        ctx->player.fall_vx = vx * 55.0;
        ctx->player.fall_vy = vy * 55.0;
        ctx->player.fall_vz = -40.0;
        ctx->player.fall_timer = 0.0;
        ctx->player.fall_dir = ((vx - vy) >= 0.0) ? 1 : -1;
        audio_play(SFX_FAIL, ctx->sound_enabled);
    } else {
        /* 完全踩空：直接垂直坠落 */
        ctx->player.state = PSTATE_FALL_VOID;
        ctx->player.fall_vx = ctx->player.dir_x * 28.0;
        ctx->player.fall_vy = ctx->player.dir_y * 28.0;
        ctx->player.fall_vz = -110.0;
        ctx->player.fall_timer = 0.0;
        audio_play(SFX_FAIL, ctx->sound_enabled);
    }
}

/* 彩蛋方块停留 2 秒触发奖励检测 */
static void update_bonus_stay(GameContext* ctx, double dt) {
    BlockNode* b = ctx->cur_block;
    int bonus_pts = 0;
    const char* label = NULL;
    char buf[48];

    if (b == NULL || b->bonus_claimed) return;
    if (ctx->player.state != PSTATE_IDLE && ctx->player.state != PSTATE_CHARGING) return;

    if (b->kind == KIND_BONUS_CUBE) {
        bonus_pts = BONUS_CUBE_SCORE;
        label = "魔方彩蛋";
    } else if (b->kind == KIND_BONUS_MUSIC) {
        bonus_pts = BONUS_MUSIC_SCORE;
        label = "音乐盒";
    } else if (b->kind == KIND_BONUS_SHOP) {
        bonus_pts = BONUS_SHOP_SCORE;
        label = "便利店";
    } else {
        return;
    }

    b->stay_timer += dt;
    if (b->stay_timer >= BONUS_STAY_TIME) {
        int final_pts = apply_mode_score(ctx->mode, bonus_pts);
        b->bonus_claimed = 1;
        ctx->score += final_pts;

        snprintf(buf, sizeof(buf), "%s +%d!", label, final_pts);
        physics_spawn_float_text(ctx, b->x, b->y, 56.0, buf, RGB(255, 118, 117));
        physics_spawn_particles(ctx, b->x, b->y, 12.0, 26, RGB(255, 210, 60), 155.0);
        spawn_ripple(ctx, b->x, b->y, b->radius * 1.45, RGB(255, 130, 110));
        audio_play(SFX_BONUS, ctx->sound_enabled);
    }
}

void physics_update_effects(GameContext* ctx, double dt) {
    int i;

    /* 顶部提示条倒计时 */
    if (ctx->toast_timer > 0.0) {
        ctx->toast_timer -= dt;
        if (ctx->toast_timer < 0.0) ctx->toast_timer = 0.0;
    }

    /* 粒子更新 */
    for (i = 0; i < MAX_PARTICLES; i++) {
        Particle* pt = &ctx->particles[i];
        if (!pt->active) continue;
        pt->life -= dt;
        if (pt->life <= 0.0) {
            pt->active = 0;
            continue;
        }
        pt->x += pt->vx * dt;
        pt->y += pt->vy * dt;
        pt->z += pt->vz * dt;
        pt->vz -= 420.0 * dt;
        if (pt->z < 0.0) {
            pt->z = 0.0;
            pt->vz *= -0.35;
        }
    }

    /* 飘字更新 */
    for (i = 0; i < MAX_FLOAT_TEXTS; i++) {
        FloatingText* ft = &ctx->float_texts[i];
        if (!ft->active) continue;
        ft->life -= dt;
        if (ft->life <= 0.0) {
            ft->active = 0;
            continue;
        }
        ft->z += 48.0 * dt;
    }

    /* 中心扩散波纹更新 */
    if (ctx->ripple.active) {
        ctx->ripple.life -= dt;
        if (ctx->ripple.life <= 0.0) {
            ctx->ripple.active = 0;
        } else {
            double progress = 1.0 - (ctx->ripple.life / ctx->ripple.max_life);
            ctx->ripple.radius = 6.0 + (ctx->ripple.max_radius - 6.0) * progress;
        }
    }
}

void physics_update(GameContext* ctx, double dt) {
    /* 1. 更新平台链表（移动方块位移 + 限时坍塌倒计时） */
    block_list_update(ctx, dt);

    /* 2. 镜头平滑插值跟踪 */
    ctx->cam_x += (ctx->cam_target_x - ctx->cam_x) * (1.0 - exp(-7.5 * dt));
    ctx->cam_y += (ctx->cam_target_y - ctx->cam_y) * (1.0 - exp(-7.5 * dt));

    /* 3. 根据棋子状态推进物理 */
    if (ctx->player.state == PSTATE_CHARGING) {
        double ratio;
        ctx->player.charge_t += dt;
        if (ctx->player.charge_t > MAX_CHARGE_TIME) {
            ctx->player.charge_t = MAX_CHARGE_TIME;
        }
        ratio = ctx->player.charge_t / MAX_CHARGE_TIME;

        /* 棋子与当前方块联动下压压缩 */
        ctx->player.scale_z = 1.0 - 0.38 * ratio;
        if (ctx->cur_block != NULL) {
            ctx->cur_block->z_offset = -9.5 * ratio;
        }

        /* 向内汇聚的聚气微粒（给玩家直观的蓄力节奏反馈） */
        if (rand() % 100 < 38) {
            double ang = rand_unit() * 2.0 * JUMP_PI;
            double dist = 28.0 + 24.0 * rand_unit();
            int i;
            for (i = 0; i < MAX_PARTICLES; i++) {
                if (!ctx->particles[i].active) {
                    Particle* pt = &ctx->particles[i];
                    pt->active = 1;
                    pt->x = ctx->player.x + cos(ang) * dist;
                    pt->y = ctx->player.y + sin(ang) * dist;
                    pt->z = 6.0 + 14.0 * rand_unit();
                    pt->vx = -cos(ang) * dist * 2.4;
                    pt->vy = -sin(ang) * dist * 2.4;
                    pt->vz = 25.0;
                    pt->max_life = 0.28;
                    pt->life = 0.28;
                    pt->size = 2 + (rand() % 2);
                    pt->color = (ctx->theme == THEME_NIGHT)
                                ? RGB(95, 240, 255)
                                : RGB(116, 125, 255);
                    break;
                }
            }
        }

        /* 每 0.16 秒触发一次音调渐升的蓄力节拍提示音 */
        ctx->charge_sfx_timer += dt;
        if (ctx->charge_sfx_timer >= 0.16) {
            ctx->charge_sfx_timer -= 0.16;
            audio_play_charge_tick(ratio, ctx->sound_enabled);
        }
    } else if (ctx->player.state == PSTATE_JUMPING) {
        double u;
        ctx->player.jump_t += dt;
        u = ctx->player.jump_t / JUMP_AIR_TIME;
        if (u >= 1.0) {
            u = 1.0;
            ctx->player.x = ctx->player.start_x + ctx->player.dir_x * ctx->player.jump_dist;
            ctx->player.y = ctx->player.start_y + ctx->player.dir_y * ctx->player.jump_dist;
            ctx->player.z = 0.0;
            resolve_landing(ctx);
        } else {
            ctx->player.x = ctx->player.start_x + ctx->player.dir_x * ctx->player.jump_dist * u;
            ctx->player.y = ctx->player.start_y + ctx->player.dir_y * ctx->player.jump_dist * u;
            ctx->player.z = 4.0 * JUMP_ARC_HEIGHT * u * (1.0 - u);
            /* 空中顺势完成一周 360° 翻转 */
            ctx->player.tilt_angle = ((ctx->player.dir_x >= ctx->player.dir_y) ? 1.0 : -1.0)
                                     * (2.0 * JUMP_PI * u);
        }
    } else if (ctx->player.state == PSTATE_FALL_EDGE || ctx->player.state == PSTATE_FALL_VOID) {
        ctx->player.fall_timer += dt;
        ctx->player.x += ctx->player.fall_vx * dt;
        ctx->player.y += ctx->player.fall_vy * dt;
        ctx->player.fall_vz -= FALL_GRAVITY * dt;
        ctx->player.z += ctx->player.fall_vz * dt;

        if (ctx->player.state == PSTATE_FALL_EDGE) {
            ctx->player.tilt_angle += ctx->player.fall_dir * 4.2 * dt;
            if (fabs(ctx->player.tilt_angle) > JUMP_PI * 0.48) {
                ctx->player.tilt_angle = ctx->player.fall_dir * JUMP_PI * 0.48;
            }
        }

        if (ctx->player.fall_timer >= 0.62) {
            if (ctx->mode == MODE_ZEN && ctx->cur_block != NULL) {
                /* 禅意模式：不结束游戏，温和复位到当前方块中心继续练手 */
                ctx->player.x = ctx->cur_block->x;
                ctx->player.y = ctx->cur_block->y;
                ctx->player.z = 0.0;
                ctx->player.scale_z = 1.0;
                ctx->player.tilt_angle = 0.0;
                ctx->player.state = PSTATE_IDLE;
                ctx->combo = 0;
                physics_spawn_particles(ctx, ctx->player.x, ctx->player.y, 8.0,
                                        16, RGB(120, 220, 200), 100.0);
                physics_spawn_float_text(ctx, ctx->player.x, ctx->player.y, 46.0,
                                         "禅意复位", RGB(80, 210, 180));
            } else {
                /* 普通 / 困难模式：进入结算弹窗并判断是否打破记录 */
                int best = storage_get_best_score(&ctx->ranks, ctx->mode);
                ctx->is_new_record = (ctx->score > 0 && ctx->score > best) ? 1 : 0;
                ctx->scene = SCENE_GAMEOVER;
            }
        }
    }

    /* 4. 检测彩蛋方块停留奖励 */
    update_bonus_stay(ctx, dt);

    /* 5. 更新特效池 */
    physics_update_effects(ctx, dt);
}
