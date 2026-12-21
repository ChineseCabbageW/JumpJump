#ifndef JUMP_PHYSICS_H
#define JUMP_PHYSICS_H

/* ============================================================================
 * physics.h —— 等轴测投影、蓄力物理、落点判定与粒子/飘字更新模块
 * ============================================================================ */

#include "types.h"

/* 将逻辑世界坐标 (wx, wy, wz) 转换为屏幕二维像素坐标 (out_sx, out_sy) */
void iso_world_to_screen(const GameContext* ctx, double wx, double wy, double wz,
                         double* out_sx, double* out_sy);

/* 开启一局新游戏（初始化方块链表、分数、道具、镜头与棋子） */
void physics_start_new_game(GameContext* ctx, GameMode mode);

/* 开始蓄力（鼠标按下或空格按下） */
void physics_begin_charge(GameContext* ctx);

/* 松手起跳（鼠标松开或空格松开） */
void physics_release_jump(GameContext* ctx);

/* 开关本跳的「落点辅助线」道具 */
void physics_toggle_assist(GameContext* ctx);

/* 计算当前棋子面向下一目标方块基准中心的单位起跳方向向量 */
void physics_compute_jump_dir(const GameContext* ctx, double* out_dx, double* out_dy);

/* 按当前蓄力时长预测滞空进度 u in [0, 1] 处的三维轨迹点（辅助线零误差复用） */
void physics_predict_point(const GameContext* ctx, double u,
                           double* out_x, double* out_y, double* out_z);

/* 每帧物理与状态推进（仅在 SCENE_PLAYING 调用） */
void physics_update(GameContext* ctx, double dt);

/* 仅更新粒子、飘字、波纹与顶部 Toast（暂停/结算时也可保持柔和收尾） */
void physics_update_effects(GameContext* ctx, double dt);

/* 生成爆发粒子特效 */
void physics_spawn_particles(GameContext* ctx, double wx, double wy, double wz,
                             int count, unsigned long color, double speed);

/* 生成向上淡出的飘字（如 "+4 连击!"） */
void physics_spawn_float_text(GameContext* ctx, double wx, double wy, double wz,
                              const char* text, unsigned long color);

/* 在顶部弹出短暂状态提示条 */
void physics_show_toast(GameContext* ctx, const char* text, double duration);

#endif /* JUMP_PHYSICS_H */
