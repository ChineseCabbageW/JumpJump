#ifndef JUMP_CONFIG_H
#define JUMP_CONFIG_H

/* ============================================================================
 * config.h —— 全局配置与常量定义
 * 环境要求：Visual Studio 2022 + EasyX（字符集请选择“使用多字节字符集”）
 * 风格约束：纯 C 风格语法（struct / 指针 / malloc-free / FILE*）
 * ============================================================================ */

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

/* 如果忘记修改 VS2022 字符集设置，给出清晰中文编译提示 */
#if defined(_MSC_VER) && defined(UNICODE)
#error "请在 VS2022 项目属性 -> 高级 -> 字符集 中选择【使用多字节字符集】后再编译！"
#endif

/* 窗口与帧率配置 */
#define WIN_WIDTH           960
#define WIN_HEIGHT          640
#define TARGET_FPS          60
#define FIXED_DT            (1.0 / 60.0)

/* 数学常数（避免依赖 MSVC 的 _USE_MATH_DEFINES） */
#define JUMP_PI             3.14159265358979323846
#define ISO_COS30           0.86602540378443864676
#define ISO_SIN30           0.50000000000000000000
#define JUMP_SQRT2          1.41421356237309504880

/* 屏幕等轴测投影参考原点（窗口中心偏下） */
#define SCREEN_ORIGIN_X     480.0
#define SCREEN_ORIGIN_Y     395.0

/* 核心物理与手感参数 */
#define MAX_CHARGE_TIME     1.40    /* 最大蓄力时长（秒） */
#define CHARGE_TO_DIST      345.0   /* 蓄力时长到水平跳跃距离的线性系数 */
#define JUMP_AIR_TIME       0.48    /* 固定滞空时间（秒），手感稳定且利于辅助线精确预测 */
#define JUMP_ARC_HEIGHT     140.0   /* 抛物线最高点高度（像素） */
#define FALL_GRAVITY        1650.0  /* 坠落重力加速度 */
#define BLOCK_DEFAULT_H     44.0    /* 默认方块厚度 */

/* 落点判定归一化阈值 */
#define CENTER_HIT_RATIO    0.22    /* 精准命中中心阈值 */
#define SAFE_LAND_RATIO     1.00    /* 安全落地阈值 */
#define EDGE_SLIP_RATIO     1.18    /* 边缘侧翻滑落阈值 */

/* 特殊方块参数 */
#define BONUS_STAY_TIME     2.00    /* 彩蛋方块停留触发加分时长（秒） */
#define BONUS_CUBE_SCORE    10      /* 魔方彩蛋加分 */
#define BONUS_MUSIC_SCORE   15      /* 音乐盒彩蛋加分 */
#define BONUS_SHOP_SCORE    20      /* 便利店彩蛋加分 */
#define TIMED_LIFE_NORMAL   3.50    /* 普通模式限时方块倒计时（秒） */
#define TIMED_LIFE_HARD     2.20    /* 困难模式限时方块倒计时（秒） */

/* 初始与队列上限 */
#define MAX_BLOCKS_KEEP     8       /* 链表中最多保留的方块节点数（超出从头部 pop+free） */
#define MAX_PARTICLES       128     /* 粒子池容量 */
#define MAX_FLOAT_TEXTS     24      /* 飘字提示池容量 */
#define MAX_RANK_COUNT      50      /* 排行榜最多保存记录数 */
#define MAX_NAME_LEN        32      /* 玩家昵称最大长度 */

/* 持久化文件路径 */
#define RANK_DAT_FILE       "rank.dat"
#define RANK_CSV_FILE       "rank.csv"
#define SAVE_DAT_FILE       "save.dat"
#define SAVE_FILE_MAGIC     0x4A554D50u /* ASCII "JUMP" */
#define SAVE_FILE_VERSION   1u

#endif /* JUMP_CONFIG_H */
