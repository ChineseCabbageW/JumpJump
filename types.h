#ifndef JUMP_TYPES_H
#define JUMP_TYPES_H

/* ============================================================================
 * types.h —— 全局枚举与核心结构体定义
 * 说明：集中定义系统状态机、动态方块链表、棋子、粒子、排行榜链表与全局上下文
 * ============================================================================ */

#include "config.h"

/* 系统场景状态机 */
typedef enum {
    SCENE_MENU = 0,     /* 主菜单 */
    SCENE_PLAYING,      /* 正常游玩中 */
    SCENE_PAUSED,       /* 暂停界面 */
    SCENE_GAMEOVER,     /* 结算弹窗 */
    SCENE_RANK,         /* 排行榜界面 */
    SCENE_HELP          /* 玩法说明界面 */
} GameScene;

/* 游戏模式 */
typedef enum {
    MODE_NORMAL = 0,    /* 普通模式：梯度解锁机关，3 次初始辅助线 */
    MODE_HARD   = 1,    /* 极速困难：开局高难，1 次初始辅助线，得分 x1.5 */
    MODE_ZEN    = 2     /* 禅意无尽：无限时机关，踩空自动复位，无限辅助线，不入榜 */
} GameMode;

/* 界面配色主题 */
typedef enum {
    THEME_DAY   = 0,    /* 日间清新主题 */
    THEME_NIGHT = 1     /* 夜间霓虹主题 */
} ThemeMode;

/* 方块几何形状 */
typedef enum {
    SHAPE_CUBOID   = 0, /* 长方体 */
    SHAPE_CYLINDER = 1  /* 圆柱体 */
} BlockShape;

/* 方块功能类型 */
typedef enum {
    KIND_NORMAL      = 0, /* 普通方块 */
    KIND_BONUS_CUBE  = 1, /* 彩蛋：魔方（停留 2s +10） */
    KIND_BONUS_MUSIC = 2, /* 彩蛋：音乐盒（停留 2s +15） */
    KIND_BONUS_SHOP  = 3, /* 彩蛋：便利店（停留 2s +20） */
    KIND_MOVING      = 4, /* 机关：沿跳跃轴往复移动方块 */
    KIND_TIMED       = 5  /* 机关：踩上后限时坍塌方块 */
} BlockKind;

/* 棋子运动状态 */
typedef enum {
    PSTATE_IDLE = 0,    /* 静止站立 */
    PSTATE_CHARGING,    /* 长按蓄力压缩中 */
    PSTATE_JUMPING,     /* 空中抛物线飞行 */
    PSTATE_FALL_EDGE,   /* 踩在边缘侧翻倒下 */
    PSTATE_FALL_VOID    /* 踩空或方块坍塌垂直坠落 */
} PlayerState;

/* 落点判定结果 */
typedef enum {
    LAND_CENTER = 0,    /* 精准命中目标方块中心 */
    LAND_NEXT,          /* 成功落在目标方块普通区域 */
    LAND_SELF,          /* 未跳出原方块（原地继续） */
    FALL_EDGE_NEXT,     /* 踩到目标方块边缘侧翻 */
    FALL_EDGE_SELF,     /* 踩到原方块边缘侧翻 */
    FALL_VOID           /* 完全踩空坠落 */
} JumpResult;

/* ============================================================================
 * 1. 动态方块单向链表节点（课设核心数据结构 ①）
 * ============================================================================ */
typedef struct BlockNode {
    int        id;            /* 唯一递增编号（存档读档时用于重建指针关联） */
    double     base_x;        /* 基准世界 X（移动方块的中心点） */
    double     base_y;        /* 基准世界 Y */
    double     x;             /* 当前世界 X */
    double     y;             /* 当前世界 Y */
    double     z_offset;      /* 竖直偏移（被蓄力压下、落地回弹、坍塌下坠） */
    double     radius;        /* 半边长（长方体）或半径（圆柱体） */
    double     height;        /* 立体厚度 */
    BlockShape shape;         /* 形状 */
    BlockKind  kind;          /* 功能类型 */
    int        dir_from_prev; /* 生成方向：0=+X(屏幕右上)，1=+Y(屏幕左上) */
    int        color_idx;     /* 主题调色板索引 */

    /* 移动方块参数 */
    double     move_amp;      /* 沿跳跃轴的往复振幅（受前后安全距离限制，绝不穿模） */
    double     move_speed;    /* 角速度（rad/s） */
    double     move_phase;    /* 当前相位 */

    /* 彩蛋与限时方块运行态 */
    int        bonus_claimed; /* 彩蛋加分是否已触发（0/1） */
    double     stay_timer;    /* 玩家在当前方块上已停留时间（秒） */
    double     life_limit;    /* 限时坍塌总时长（秒） */
    int        timer_active;  /* 玩家踩上后激活倒计时（0/1） */
    int        collapsed;     /* 是否已坍塌（0/1） */

    struct BlockNode* next;   /* 单向链表后继指针 */
} BlockNode;

typedef struct {
    BlockNode* head;          /* 链头：最旧方块（超出窗口后从头部释放） */
    BlockNode* tail;          /* 链尾：最新目标方块 */
    int        count;         /* 当前节点总数 */
    int        next_id;       /* 自增编号分配器 */
} BlockList;

/* ============================================================================
 * 2. 棋子、粒子与飘字结构体
 * ============================================================================ */
typedef struct {
    double      x;            /* 世界坐标 X */
    double      y;            /* 世界坐标 Y */
    double      z;            /* 世界高度 Z（0 表示方块顶面） */
    double      start_x;      /* 本次起跳点 X */
    double      start_y;      /* 本次起跳点 Y */
    double      dir_x;        /* 起跳单位方向向量 X */
    double      dir_y;        /* 起跳单位方向向量 Y */
    double      jump_dist;    /* 本次跳跃水平总位移 */
    double      jump_t;       /* 空中已飞行时间 */
    double      charge_t;     /* 当前蓄力时长 */
    double      scale_z;      /* 竖直压缩系数（1.0 正常，最小 0.62） */
    double      tilt_angle;   /* 空中翻滚角 / 侧翻倾角（弧度） */
    double      fall_vz;      /* 坠落竖直速度 */
    double      fall_vx;      /* 侧翻水平滑落速度 X */
    double      fall_vy;      /* 侧翻水平滑落速度 Y */
    double      fall_timer;   /* 坠落动画计时 */
    int         fall_dir;     /* 侧翻方向（+1/-1） */
    PlayerState state;        /* 当前状态 */
} Player;

typedef struct {
    int    active;            /* 是否存活 */
    double x, y, z;           /* 世界坐标 */
    double vx, vy, vz;        /* 速度 */
    double life;              /* 剩余寿命（秒） */
    double max_life;          /* 初始寿命 */
    int    size;              /* 像素半径 */
    unsigned long color;      /* COLORREF 颜色值 */
} Particle;

typedef struct {
    int    active;            /* 是否存活 */
    double x, y, z;           /* 世界坐标 */
    double life;              /* 剩余寿命（秒） */
    double max_life;          /* 初始寿命 */
    char   text[48];          /* 飘字内容（如 "+4 连击!"） */
    unsigned long color;      /* 文本颜色 */
} FloatingText;

/* 中心命中扩散光环特效 */
typedef struct {
    int    active;
    double x, y;              /* 世界坐标中心 */
    double radius;            /* 当前扩散半径 */
    double max_radius;        /* 最大扩散半径 */
    double life;              /* 剩余寿命 */
    double max_life;          /* 总寿命 */
    unsigned long color;
} RippleEffect;

/* ============================================================================
 * 3. 排行榜单向链表节点（课设核心数据结构 ②）
 * ============================================================================ */
typedef struct RankNode {
    char             name[MAX_NAME_LEN]; /* 玩家昵称 */
    int              score;              /* 最终得分 */
    int              max_combo;          /* 本局最高中心连击数 */
    GameMode         mode;               /* 所属模式 */
    char             date[20];           /* 日期时间 "YYYY-MM-DD HH:MM" */
    struct RankNode* next;               /* 后继指针 */
} RankNode;

typedef struct {
    RankNode* head;
    int       count;
} RankList;

/* 简易按钮矩形热区结构 */
typedef struct {
    int x1, y1, x2, y2;
} UiRect;

/* ============================================================================
 * 4. 全局游戏上下文（集中管理全部运行态，避免零散全局变量）
 * ============================================================================ */
typedef struct {
    /* 顶层场景与系统设置 */
    GameScene scene;
    GameMode  mode;
    ThemeMode theme;
    int       sound_enabled;      /* 音效开关（1 开 / 0 关） */
    int       running;            /* 主循环运行标志 */
    int       has_save_file;      /* 本地是否存在可用存档 */
    double    elapsed_time;       /* 程序累计运行时间（用于动画背景/闪烁） */

    /* 局内计分与道具 */
    int       score;              /* 当前得分 */
    int       combo;              /* 当前连续精准中心次数 */
    int       max_combo;          /* 本局历史最高连击 */
    int       jump_count;         /* 本局成功跳跃总步数 */
    int       assist_charges;     /* 剩余落点辅助线次数 */
    int       assist_armed;       /* 本跳是否已开启辅助线（1 开启 / 0 关闭） */
    int       score_submitted;    /* 本局结算分数是否已写入排行榜 */
    int       is_new_record;      /* 本局是否打破当前模式最高分 */

    /* 镜头平滑跟随 */
    double    cam_x;
    double    cam_y;
    double    cam_target_x;
    double    cam_target_y;

    /* 实时输入状态 */
    int       mouse_x;
    int       mouse_y;
    int       mouse_charging;     /* 鼠标左键按住蓄力中 */
    int       space_charging;     /* 空格键按住蓄力中 */
    double    charge_sfx_timer;   /* 蓄力滴答音效节拍计时 */

    /* 核心对象 */
    BlockList  blocks;            /* 动态平台链表 */
    BlockNode* cur_block;         /* 玩家当前所在方块指针 */
    BlockNode* next_block;        /* 下一个目标方块指针 */
    Player     player;            /* 棋子对象 */

    /* 视觉特效池 */
    Particle     particles[MAX_PARTICLES];
    FloatingText float_texts[MAX_FLOAT_TEXTS];
    RippleEffect ripple;

    /* 排行榜数据与界面过滤状态 */
    RankList  ranks;
    int       rank_filter_mode;   /* -1=全部，0=普通，1=困难 */
    char      rank_search[MAX_NAME_LEN]; /* 按昵称模糊搜索关键字 */
    int       rank_page;          /* 排行榜分页页码 */

    /* 顶部短暂提示条（如“存档已保存”、“已导出 rank.csv”） */
    char      toast_text[96];
    double    toast_timer;
} GameContext;

#endif /* JUMP_TYPES_H */
