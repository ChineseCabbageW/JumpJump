#ifndef JUMP_BLOCK_LIST_H
#define JUMP_BLOCK_LIST_H

/* ============================================================================
 * block_list.h —— 动态平台单向链表管理模块
 * 职责：创建/销毁方块节点、动态难度生成下一跳方块、链表头删回收、移动/限时机关更新
 * ============================================================================ */

#include "types.h"

/* 初始化空方块链表 */
void block_list_init(BlockList* list);

/* 释放链表中所有节点并重置为空 */
void block_list_clear(BlockList* list);

/* 动态分配一个新方块节点（分配失败返回 NULL） */
BlockNode* block_create_node(int id, double x, double y, double radius,
                             BlockShape shape, BlockKind kind,
                             int dir_from_prev, int color_idx);

/* 尾插法将节点加入链表 */
void block_list_push_back(BlockList* list, BlockNode* node);

/* 头删法移除并释放最旧方块（不会释放 keep_node 及其后节点） */
void block_list_trim_old(BlockList* list, const BlockNode* cur_block);

/* 根据方块 id 在链表中查找节点指针（读档重建引用时使用） */
BlockNode* block_list_find_by_id(const BlockList* list, int id);

/* 初始化一局新游戏的前 2 个起始方块 */
void block_list_setup_initial(GameContext* ctx);

/* 按当前分数与游戏模式难度曲线，在链表尾部生成下一个新方块 */
BlockNode* block_list_spawn_next(GameContext* ctx);

/* 每帧更新移动方块的简谐位移，以及限时方块的倒计时与坍塌动画 */
void block_list_update(GameContext* ctx, double dt);

#endif /* JUMP_BLOCK_LIST_H */
