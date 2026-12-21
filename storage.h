#ifndef JUMP_STORAGE_H
#define JUMP_STORAGE_H

/* ============================================================================
 * storage.h —— 持久化存储与排行榜链表管理模块
 * 职责：
 *   1. 排行榜单向链表的二进制读写（rank.dat）、归并排序、最高分查询、CSV 导出
 *   2. 局内完整状态与动态方块链表的单槽位二进制存档/读档（save.dat）
 * ============================================================================ */

#include "types.h"

/* 初始化空排行榜链表 */
void storage_rank_init(RankList* list);

/* 释放排行榜链表全部节点 */
void storage_rank_clear(RankList* list);

/* 从 rank.dat 加载排行榜到链表 */
void storage_rank_load(RankList* list);

/* 将排行榜链表持久化写入 rank.dat（成功返回 1，失败返回 0） */
int storage_rank_save(const RankList* list);

/* 对排行榜链表执行归并排序（按分数降序，同分按最高连击降序） */
void storage_rank_sort(RankList* list);

/* 录入新战绩：清洗昵称、附带系统时间戳、插表排序截断并立刻存盘 */
void storage_rank_add(RankList* list, const char* name, int score,
                      int max_combo, GameMode mode);

/* 查询指定模式当前历史最高分（无记录返回 0） */
int storage_get_best_score(const RankList* list, GameMode mode);

/* 一键导出排行榜到 CSV 文本文件（兼容 Excel 直接双击打开） */
int storage_rank_export_csv(const RankList* list, const char* filename);

/* 检测本地是否存在合法可用的单槽位存档（save.dat） */
int storage_save_exists(void);

/* 将当前对局状态与动态方块链表完整序列化写入 save.dat */
int storage_game_save(const GameContext* ctx);

/* 从 save.dat 反序列化恢复对局状态、重建方块链表并还原当前/目标指针 */
int storage_game_load(GameContext* ctx);

#endif /* JUMP_STORAGE_H */
