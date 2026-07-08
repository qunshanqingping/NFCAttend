#ifndef __UI_STATE_MACHINE_H
#define __UI_STATE_MACHINE_H

#include "cmsis_os.h"
#include "bsp_rtc.h"

/* ============================================================ */
/*                       类型定义                                */
/* ============================================================ */

/* 卡片账户头结构 (扇区0 块1, 共16字节) */
typedef struct {
    uint8_t cid[4];       /* 卡号 (等于UID) */
    uint8_t sid[4];       /* 工号 (学号/员工编号) */
    uint8_t pts[4];       /* 积分 (预留, 默认0) */
    uint8_t card_type;    /* 卡类型: 0=普通, 1=图像, 2=管理 */
    uint8_t card_status;  /* 状态标志 (预留, 默认0) */
    uint8_t checksum[2];  /* 校验和 (前14字节累加和) */
} CardHeader_t;

/* 卡片完整数据结构 */
typedef struct {
    CardHeader_t header;            /* 账户头 */
    uint8_t avatar[384];            /* 头像图像 48x64 */
    uint8_t name_img[160];          /* 姓名图像 80x16 */
    uint8_t dept_img[160];          /* 部门图像 80x16 */
    uint8_t card_sn[4];             /* 卡片序列号 */
    uint8_t is_valid;               /* 数据是否有效 */
} CardData_t;

/* UI 状态枚举 */
typedef enum {
    UI_STATE_BOOT = 0,    /* 开机状态 */
    UI_STATE_CLOCK,       /* 时钟状态 (默认界面) */
    UI_STATE_RESULT,      /* 结果状态 */
    UI_STATE_TIMESET,     /* 时间设置状态 */
    UI_STATE_ADMIN,       /* 管理员设置状态 */
} UI_State_t;

/* 终端考勤模式枚举 */
typedef enum {
    TERM_MODE_IN = 0,     /* 入场机 */
    TERM_MODE_OUT,        /* 出场机 */
    TERM_MODE_BOTH,       /* 出入场机 */
} Term_Mode_t;

/* 考勤状态枚举 */
typedef enum {
    ATTEND_INVALID = 0,   /* 无效 */
    ATTEND_ENTRY,         /* 入场 */
    ATTEND_EXIT,          /* 离场 */
    ATTEND_DUPLICATE,     /* 重复 */
} Attend_Status_t;

/* 按键事件 (通过队列传递给 GUI 任务) */
typedef struct {
    uint8_t key_index;    /* 按键索引 0-5 */
    uint8_t event;        /* Key_Event_t 位掩码 */
} KeyEvent_t;

/* 系统配置 (持久化到 W25Qxx) */
typedef struct {
    uint32_t magic;       /* 魔数, 用于判断是否已初始化 */
    uint8_t  device_id;   /* 设备编号 */
    uint8_t  term_mode;   /* 考勤模式 (Term_Mode_t) */
    uint8_t  reserved[2]; /* 预留 4 字节对齐 */
} SysConfig_t;

/* 考勤记录 (用于出入场机的在场状态判断) */
typedef struct {
    uint8_t  last_cid[4]; /* 上次刷卡的 CID */
    uint32_t last_tick;   /* 上次刷卡的系统时间戳 (ms) */
    uint8_t  in_flag;     /* 是否在场 (出入场机用) */
    uint8_t  last_status; /* 上次考勤状态 */
} AttendRecord_t;

/* ============================================================ */
/*                       宏定义                                  */
/* ============================================================ */

#define SYS_CONFIG_MAGIC      0x4E464331U   /* "NFC1" */
#define SYS_CONFIG_FLASH_ADDR 0x1000U       /* W25Qxx 扇区 1 起始地址 */
#define SYS_CONFIG_SECTOR     1U

#define ATTEND_DUPLICATE_WINDOW_MS  10000U

/* NFC 卡校验和检查: 1=启用校验, 0=跳过校验(默认) */
#define NFC_CHECKSUM_VERIFY  0U

/* ============================================================ */
/*                    extern 变量声明                            */
/* ============================================================ */

/* UI 状态共享变量 */
extern volatile UI_State_t g_uiState;

/* 系统配置 (开机时从 Flash 加载) */
extern SysConfig_t g_sysConfig;

/* 考勤记录 */
extern AttendRecord_t g_attendRecord;

/* 按键事件队列 (Key 任务 → GUI 任务) */
extern osMessageQueueId_t keyQueueHandle;

/* 刷卡事件通知 (NFC 任务 → GUI 任务) */
extern volatile uint8_t g_cardEvent;
extern volatile uint8_t g_scanProgress;
extern CardData_t g_resultCard;
extern Attend_Status_t g_resultStatus;
extern uint32_t g_resultDuration;
extern BSP_RTC_DateTime_t g_resultTime;

/* 初始化完成事件标志 (定义在 freertos.c, 多个任务等待) */
extern osEventFlagsId_t initEventId;

/* 温度共享变量和互斥锁 (定义在 freertos.c, GUI 任务读取显示) */
extern float g_temperature;
extern osMutexId_t tempMutexHandle;

/* ============================================================ */
/*                    函数声明                                   */
/* ============================================================ */

void UI_LoadConfig(void);
void UI_SaveConfig(void);
Attend_Status_t UI_ProcessAttendance(CardData_t *card, uint32_t *outDuration);
void UI_GuiTaskMain(void *argument);

#endif /* __UI_STATE_MACHINE_H */
