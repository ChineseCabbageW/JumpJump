/* ============================================================================
 * storage.cpp —— 排行榜链表（归并排序/CSV导出）与单槽位链表序列化存取实现
 * ============================================================================ */

#include "storage.h"
#include "block_list.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ============================================================================
 * 1. 排行榜二进制存储记录与存档文件头（不含指针，确保跨运行安全读写）
 * ============================================================================ */
typedef struct {
    char     name[MAX_NAME_LEN];
    int      score;
    int      max_combo;
    int      mode;
    char     date[20];
} RankDiskRecord;

typedef struct {
    uint32_t magic;
    uint32_t version;
    int      mode;
    int      score;
    int      combo;
    int      max_combo;
    int      jump_count;
    int      assist_charges;
    int      assist_armed;
    double   cam_x;
    double   cam_y;
    double   cam_target_x;
    double   cam_target_y;
    double   player_x;
    double   player_y;
    int      cur_block_id;
    int      next_block_id;
    int      block_next_id;
    int      block_count;
} SaveFileHeader;

typedef struct {
    int        id;
    double     base_x;
    double     base_y;
    double     x;
    double     y;
    double     z_offset;
    double     radius;
    double     height;
    int        shape;
    int        kind;
    int        dir_from_prev;
    int        color_idx;
    double     move_amp;
    double     move_speed;
    double     move_phase;
    int        bonus_claimed;
    double     stay_timer;
    double     life_limit;
    int        timer_active;
    int        collapsed;
} BlockDiskRecord;

/* ============================================================================
 * 2. 排行榜单向链表操作与 O(N log N) 链表归并排序
 * ============================================================================ */
void storage_rank_init(RankList* list) {
    if (list == NULL) return;
    list->head = NULL;
    list->count = 0;
}

void storage_rank_clear(RankList* list) {
    RankNode* p;
    RankNode* nxt;
    if (list == NULL) return;
    p = list->head;
    while (p != NULL) {
        nxt = p->next;
        free(p);
        p = nxt;
    }
    list->head = NULL;
    list->count = 0;
}

/* 比较器：返回 1 表示 a 应排在 b 之前（分数降序，同分按最高连击降序） */
static int rank_comes_before(const RankNode* a, const RankNode* b) {
    if (a->score != b->score) {
        return a->score > b->score;
    }
    return a->max_combo >= b->max_combo;
}

/* 合并两条有序单向链表 */
static RankNode* merge_sorted_lists(RankNode* a, RankNode* b) {
    RankNode dummy;
    RankNode* tail = &dummy;
    dummy.next = NULL;

    while (a != NULL && b != NULL) {
        if (rank_comes_before(a, b)) {
            tail->next = a;
            a = a->next;
        } else {
            tail->next = b;
            b = b->next;
        }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;
    return dummy.next;
}

/* 快慢指针切分 + 递归归并排序 */
static RankNode* merge_sort_nodes(RankNode* head) {
    RankNode* slow;
    RankNode* fast;
    RankNode* mid;

    if (head == NULL || head->next == NULL) {
        return head;
    }
    slow = head;
    fast = head->next;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    mid = slow->next;
    slow->next = NULL;

    return merge_sorted_lists(merge_sort_nodes(head), merge_sort_nodes(mid));
}

void storage_rank_sort(RankList* list) {
    if (list == NULL || list->head == NULL) return;
    list->head = merge_sort_nodes(list->head);
}

/* 截断超出上限的尾部低分记录并释放内存 */
static void rank_trim_excess(RankList* list) {
    RankNode* p;
    int idx = 1;
    if (list == NULL || list->count <= MAX_RANK_COUNT) return;

    p = list->head;
    while (p != NULL && idx < MAX_RANK_COUNT) {
        p = p->next;
        idx++;
    }
    if (p != NULL && p->next != NULL) {
        RankNode* del = p->next;
        p->next = NULL;
        while (del != NULL) {
            RankNode* nxt = del->next;
            free(del);
            del = nxt;
            list->count--;
        }
    }
}

void storage_rank_load(RankList* list) {
    FILE* fp;
    RankDiskRecord rec;
    RankNode* tail = NULL;

    storage_rank_clear(list);
    fp = fopen(RANK_DAT_FILE, "rb");
    if (fp == NULL) {
        return;
    }

    while (fread(&rec, sizeof(RankDiskRecord), 1, fp) == 1) {
        RankNode* node = (RankNode*)malloc(sizeof(RankNode));
        if (node == NULL) break;
        memset(node, 0, sizeof(RankNode));
        strncpy(node->name, rec.name, MAX_NAME_LEN - 1);
        node->score = rec.score;
        node->max_combo = rec.max_combo;
        node->mode = (rec.mode == MODE_HARD) ? MODE_HARD : MODE_NORMAL;
        strncpy(node->date, rec.date, sizeof(node->date) - 1);
        node->next = NULL;

        if (list->head == NULL) {
            list->head = node;
            tail = node;
        } else {
            tail->next = node;
            tail = node;
        }
        list->count++;
    }
    fclose(fp);
    storage_rank_sort(list);
}

int storage_rank_save(const RankList* list) {
    FILE* fp;
    const RankNode* p;
    if (list == NULL) return 0;

    fp = fopen(RANK_DAT_FILE, "wb");
    if (fp == NULL) return 0;

    p = list->head;
    while (p != NULL) {
        RankDiskRecord rec;
        memset(&rec, 0, sizeof(rec));
        strncpy(rec.name, p->name, MAX_NAME_LEN - 1);
        rec.score = p->score;
        rec.max_combo = p->max_combo;
        rec.mode = (int)p->mode;
        strncpy(rec.date, p->date, sizeof(rec.date) - 1);
        fwrite(&rec, sizeof(RankDiskRecord), 1, fp);
        p = p->next;
    }
    fclose(fp);
    return 1;
}

/* 清洗玩家输入的昵称（去掉会破坏 CSV 结构的逗号与换行符） */
static void sanitize_name(const char* raw, char* out, size_t out_size) {
    size_t i = 0;
    size_t j = 0;
    if (raw != NULL) {
        while (raw[i] != '\0' && j + 1 < out_size) {
            char c = raw[i++];
            if (c == ',' || c == '\r' || c == '\n' || c == '"') {
                c = ' ';
            }
            out[j++] = c;
        }
    }
    out[j] = '\0';

    /* 若全为空白则回退默认昵称 */
    while (j > 0 && out[j - 1] == ' ') {
        out[--j] = '\0';
    }
    if (j == 0) {
        strncpy(out, "无名跳客", out_size - 1);
        out[out_size - 1] = '\0';
    }
}

void storage_rank_add(RankList* list, const char* name, int score,
                      int max_combo, GameMode mode) {
    RankNode* node;
    time_t now;
    struct tm* tm_info;

    if (list == NULL || mode == MODE_ZEN) return;

    node = (RankNode*)malloc(sizeof(RankNode));
    if (node == NULL) return;
    memset(node, 0, sizeof(RankNode));

    sanitize_name(name, node->name, sizeof(node->name));
    node->score = score;
    node->max_combo = max_combo;
    node->mode = mode;

    now = time(NULL);
    tm_info = localtime(&now);
    if (tm_info != NULL) {
        strftime(node->date, sizeof(node->date), "%Y-%m-%d %H:%M", tm_info);
    } else {
        strncpy(node->date, "2026-01-01 00:00", sizeof(node->date) - 1);
    }

    /* 头插后归并排序并截断写盘 */
    node->next = list->head;
    list->head = node;
    list->count++;

    storage_rank_sort(list);
    rank_trim_excess(list);
    storage_rank_save(list);
}

int storage_get_best_score(const RankList* list, GameMode mode) {
    const RankNode* p;
    if (list == NULL) return 0;
    p = list->head;
    while (p != NULL) {
        if (p->mode == mode) {
            return p->score; /* 链表已按分数降序排列，首条命中即最高分 */
        }
        p = p->next;
    }
    return 0;
}

int storage_rank_export_csv(const RankList* list, const char* filename) {
    FILE* fp;
    const RankNode* p;
    int rank_idx = 1;

    if (list == NULL || filename == NULL) return 0;
    fp = fopen(filename, "w");
    if (fp == NULL) return 0;

    fprintf(fp, "排名,玩家昵称,得分,最高连击,游戏模式,记录时间\n");
    p = list->head;
    while (p != NULL) {
        const char* mode_str = (p->mode == MODE_HARD) ? "极速困难" : "普通模式";
        fprintf(fp, "%d,%s,%d,%d,%s,%s\n",
                rank_idx, p->name, p->score, p->max_combo, mode_str, p->date);
        rank_idx++;
        p = p->next;
    }
    fclose(fp);
    return 1;
}

/* ============================================================================
 * 3. 单槽位游戏存档/读档（含魔数与版本号校验 + 动态链表完整序列化）
 * ============================================================================ */
int storage_save_exists(void) {
    FILE* fp = fopen(SAVE_DAT_FILE, "rb");
    SaveFileHeader hdr;
    int valid = 0;

    if (fp == NULL) return 0;
    if (fread(&hdr, sizeof(SaveFileHeader), 1, fp) == 1) {
        if (hdr.magic == SAVE_FILE_MAGIC &&
            hdr.version == SAVE_FILE_VERSION &&
            hdr.block_count >= 2 &&
            hdr.block_count <= MAX_BLOCKS_KEEP + 8) {
            valid = 1;
        }
    }
    fclose(fp);
    return valid;
}

int storage_game_save(const GameContext* ctx) {
    FILE* fp;
    SaveFileHeader hdr;
    const BlockNode* p;

    if (ctx == NULL || ctx->cur_block == NULL || ctx->next_block == NULL) {
        return 0;
    }

    fp = fopen(SAVE_DAT_FILE, "wb");
    if (fp == NULL) return 0;

    memset(&hdr, 0, sizeof(hdr));
    hdr.magic          = SAVE_FILE_MAGIC;
    hdr.version        = SAVE_FILE_VERSION;
    hdr.mode           = (int)ctx->mode;
    hdr.score          = ctx->score;
    hdr.combo          = ctx->combo;
    hdr.max_combo      = ctx->max_combo;
    hdr.jump_count     = ctx->jump_count;
    hdr.assist_charges = ctx->assist_charges;
    hdr.assist_armed   = ctx->assist_armed;
    hdr.cam_x          = ctx->cam_x;
    hdr.cam_y          = ctx->cam_y;
    hdr.cam_target_x   = ctx->cam_target_x;
    hdr.cam_target_y   = ctx->cam_target_y;
    /* 存档时统一落回当前方块安全位置，避免在空中半途读档造成异常 */
    hdr.player_x       = ctx->cur_block->x;
    hdr.player_y       = ctx->cur_block->y;
    hdr.cur_block_id   = ctx->cur_block->id;
    hdr.next_block_id  = ctx->next_block->id;
    hdr.block_next_id  = ctx->blocks.next_id;
    hdr.block_count    = ctx->blocks.count;

    if (fwrite(&hdr, sizeof(SaveFileHeader), 1, fp) != 1) {
        fclose(fp);
        return 0;
    }

    p = ctx->blocks.head;
    while (p != NULL) {
        BlockDiskRecord b;
        memset(&b, 0, sizeof(b));
        b.id            = p->id;
        b.base_x        = p->base_x;
        b.base_y        = p->base_y;
        b.x             = p->x;
        b.y             = p->y;
        b.z_offset      = 0.0;
        b.radius        = p->radius;
        b.height        = p->height;
        b.shape         = (int)p->shape;
        b.kind          = (int)p->kind;
        b.dir_from_prev = p->dir_from_prev;
        b.color_idx     = p->color_idx;
        b.move_amp      = p->move_amp;
        b.move_speed    = p->move_speed;
        b.move_phase    = p->move_phase;
        b.bonus_claimed = p->bonus_claimed;
        b.stay_timer    = p->stay_timer;
        b.life_limit    = p->life_limit;
        b.timer_active  = p->timer_active;
        b.collapsed     = p->collapsed;

        if (fwrite(&b, sizeof(BlockDiskRecord), 1, fp) != 1) {
            fclose(fp);
            return 0;
        }
        p = p->next;
    }

    fclose(fp);
    return 1;
}

int storage_game_load(GameContext* ctx) {
    FILE* fp;
    SaveFileHeader hdr;
    BlockList temp_list;
    int i;
    BlockNode* found_cur;
    BlockNode* found_next;

    if (ctx == NULL) return 0;

    fp = fopen(SAVE_DAT_FILE, "rb");
    if (fp == NULL) return 0;

    if (fread(&hdr, sizeof(SaveFileHeader), 1, fp) != 1 ||
        hdr.magic != SAVE_FILE_MAGIC ||
        hdr.version != SAVE_FILE_VERSION ||
        hdr.block_count < 2 ||
        hdr.block_count > MAX_BLOCKS_KEEP + 8) {
        fclose(fp);
        return 0;
    }

    /* 先在临时链表中完整反序列化，全部成功后再提交，避免半损坏状态 */
    block_list_init(&temp_list);
    for (i = 0; i < hdr.block_count; i++) {
        BlockDiskRecord b;
        BlockNode* node;
        if (fread(&b, sizeof(BlockDiskRecord), 1, fp) != 1) {
            block_list_clear(&temp_list);
            fclose(fp);
            return 0;
        }
        node = block_create_node(b.id, b.base_x, b.base_y, b.radius,
                                 (BlockShape)b.shape, (BlockKind)b.kind,
                                 b.dir_from_prev, b.color_idx);
        if (node == NULL) {
            block_list_clear(&temp_list);
            fclose(fp);
            return 0;
        }
        node->x             = b.x;
        node->y             = b.y;
        node->z_offset      = b.z_offset;
        node->height        = b.height;
        node->move_amp      = b.move_amp;
        node->move_speed    = b.move_speed;
        node->move_phase    = b.move_phase;
        node->bonus_claimed = b.bonus_claimed;
        node->stay_timer    = b.stay_timer;
        node->life_limit    = b.life_limit;
        node->timer_active  = b.timer_active;
        node->collapsed     = b.collapsed;
        block_list_push_back(&temp_list, node);
    }
    fclose(fp);

    temp_list.next_id = hdr.block_next_id;
    found_cur = block_list_find_by_id(&temp_list, hdr.cur_block_id);
    found_next = block_list_find_by_id(&temp_list, hdr.next_block_id);
    if (found_cur == NULL || found_next == NULL) {
        block_list_clear(&temp_list);
        return 0;
    }

    /* 提交恢复全部运行态 */
    block_list_clear(&ctx->blocks);
    ctx->blocks         = temp_list;
    ctx->cur_block      = found_cur;
    ctx->next_block     = found_next;
    ctx->mode           = (hdr.mode >= MODE_NORMAL && hdr.mode <= MODE_ZEN)
                          ? (GameMode)hdr.mode : MODE_NORMAL;
    ctx->score          = hdr.score;
    ctx->combo          = hdr.combo;
    ctx->max_combo      = hdr.max_combo;
    ctx->jump_count     = hdr.jump_count;
    ctx->assist_charges = hdr.assist_charges;
    ctx->assist_armed   = hdr.assist_armed;
    ctx->cam_x          = hdr.cam_x;
    ctx->cam_y          = hdr.cam_y;
    ctx->cam_target_x   = hdr.cam_target_x;
    ctx->cam_target_y   = hdr.cam_target_y;
    ctx->score_submitted = 0;
    ctx->is_new_record  = 0;
    ctx->mouse_charging = 0;
    ctx->space_charging = 0;

    memset(&ctx->player, 0, sizeof(Player));
    ctx->player.x       = hdr.player_x;
    ctx->player.y       = hdr.player_y;
    ctx->player.z       = 0.0;
    ctx->player.scale_z = 1.0;
    ctx->player.state   = PSTATE_IDLE;

    memset(ctx->particles, 0, sizeof(ctx->particles));
    memset(ctx->float_texts, 0, sizeof(ctx->float_texts));
    memset(&ctx->ripple, 0, sizeof(ctx->ripple));

    ctx->scene = SCENE_PLAYING;
    return 1;
}
