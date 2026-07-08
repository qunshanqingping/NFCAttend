/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ui_state_machine.c
  * @brief   OLED UI 状态机实现 (BOOT/CLOCK/RESULT/TIMESET/ADMIN)
  ******************************************************************************
  */
/* USER CODE END Header */

#include "ui_state_machine.h"
#include "GUI.h"
#include "w25qxx.h"
#include "key.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================ */
/*                    全局变量定义                               */
/* ============================================================ */

volatile UI_State_t g_uiState = UI_STATE_BOOT;
SysConfig_t g_sysConfig;
AttendRecord_t g_attendRecord;
osMessageQueueId_t keyQueueHandle;
volatile uint8_t g_cardEvent = 0;
volatile uint8_t g_scanProgress = 0;
CardData_t g_resultCard;
Attend_Status_t g_resultStatus;
uint32_t g_resultDuration;
BSP_RTC_DateTime_t g_resultTime;

/* ============================================================ */
/*                    文件内静态变量                             */
/* ============================================================ */

static int s_weatherOffset = 128;
static uint8_t s_timeFieldIdx = 0;
static BSP_RTC_DateTime_t s_editTime;
static uint8_t s_timeSetInited = 0;
static uint8_t s_adminItemIdx = 0;
static uint8_t s_adminInited = 0;

/* 64x64 HDU 开机 Logo (1bpp, 按行存储, 64行x8字节=512字节) */
static GUI_CONST_STORAGE unsigned char _acHDU[] = {
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x1E, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x1F, 0x80, 0x03, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x3F, 0xC0, 0x07, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x3F, 0xE0, 0x0F, 0x00,
   0x00, 0x00, 0x0F, 0x00, 0x7F, 0xE0, 0x3F, 0x80,
   0x00, 0x00, 0x0F, 0xC0, 0x7F, 0xF0, 0x7F, 0x80,
   0x00, 0x00, 0x0F, 0xF0, 0x7F, 0xF1, 0xFF, 0x80,
   0x00, 0x00, 0x0F, 0xFC, 0x7F, 0xF9, 0xFF, 0x80,
   0x00, 0x00, 0x1F, 0xFE, 0x3F, 0xF9, 0xFF, 0x80,
   0x00, 0x00, 0x1F, 0xFF, 0x1F, 0xF8, 0xFF, 0x80,
   0x00, 0x00, 0x1F, 0xFF, 0x9F, 0xFC, 0xFF, 0x80,
   0x00, 0x00, 0x1F, 0xFF, 0xCF, 0xFC, 0xFF, 0x80,
   0x00, 0x00, 0x3F, 0xFF, 0xC7, 0xFC, 0xFF, 0x80,
   0x00, 0x00, 0x3F, 0xFF, 0xE7, 0xFC, 0xFF, 0x80,
   0x00, 0x00, 0x07, 0xFF, 0xE3, 0xFC, 0xFF, 0x80,
   0x00, 0x00, 0x00, 0xFF, 0xF3, 0xFC, 0xFF, 0x80,
   0x00, 0x00, 0x00, 0x3F, 0xF3, 0xFC, 0xFF, 0x80,
   0x00, 0x00, 0x00, 0x1F, 0xF9, 0xFC, 0xFF, 0x00,
   0x00, 0x00, 0x00, 0x0F, 0xF9, 0xFC, 0xFF, 0x00,
   0x00, 0x00, 0x00, 0x07, 0xF9, 0xFC, 0xFF, 0x00,
   0x00, 0x00, 0x00, 0x03, 0xFD, 0xFC, 0xFE, 0x00,
   0x00, 0x00, 0xF8, 0x01, 0xFC, 0xFC, 0xFE, 0x00,
   0x00, 0x07, 0xC0, 0x01, 0xFC, 0xFD, 0xFE, 0x00,
   0x00, 0x3F, 0x00, 0x00, 0xFC, 0xF9, 0xFC, 0x00,
   0x00, 0x7C, 0x00, 0x00, 0xFC, 0xF9, 0xF8, 0x00,
   0x01, 0xF8, 0x00, 0x00, 0xFC, 0xFB, 0xF8, 0x00,
   0x03, 0xF0, 0x00, 0x00, 0xFC, 0xF3, 0xF0, 0x00,
   0x07, 0xE0, 0x00, 0x00, 0x79, 0xF7, 0xF0, 0x00,
   0x0F, 0xC0, 0x00, 0x00, 0x79, 0xE7, 0xE0, 0x00,
   0x1F, 0xC0, 0x00, 0x00, 0x79, 0xEF, 0xC0, 0x00,
   0x1F, 0x80, 0x00, 0x00, 0xF3, 0xCF, 0x80, 0x00,
   0x3F, 0x80, 0x00, 0x00, 0xF3, 0x9F, 0x00, 0x00,
   0x3F, 0x80, 0x00, 0x00, 0xE7, 0xBE, 0x00, 0x00,
   0x3F, 0x80, 0x00, 0x00, 0xE7, 0x7C, 0x00, 0x00,
   0x3F, 0xC0, 0x00, 0x01, 0xCE, 0xF0, 0x00, 0x00,
   0x3F, 0xC0, 0x00, 0x01, 0x9D, 0xE0, 0x00, 0x00,
   0x3F, 0xC0, 0x00, 0x03, 0x33, 0x80, 0x00, 0x04,
   0x3F, 0xE0, 0x00, 0x06, 0x66, 0x00, 0x00, 0x08,
   0x3F, 0xF0, 0x00, 0x0D, 0x98, 0x00, 0x00, 0x30,
   0x1F, 0xF0, 0x00, 0x13, 0x20, 0x00, 0x00, 0x60,
   0x1F, 0xFC, 0x00, 0x4C, 0x00, 0x00, 0x01, 0xC0,
   0x0F, 0xFE, 0x00, 0x00, 0x00, 0x00, 0x07, 0x80,
   0x0F, 0xFF, 0x80, 0x00, 0x00, 0x00, 0x1F, 0x00,
   0x07, 0xFF, 0xE0, 0x00, 0x00, 0x00, 0x7C, 0x00,
   0x03, 0xFF, 0xFC, 0x00, 0x00, 0x07, 0xF8, 0x00,
   0x01, 0xFF, 0xFF, 0xF0, 0x01, 0xFF, 0xE0, 0x00,
   0x00, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00,
   0x00, 0x1F, 0xFF, 0xFF, 0xFF, 0xFC, 0x00, 0x00,
   0x00, 0x07, 0xFF, 0xFF, 0xFF, 0xE0, 0x00, 0x00,
   0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x0F, 0xFF, 0xC0, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x47, 0x39, 0xC0, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x45, 0x21, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x47, 0x39, 0xC0, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x41, 0x09, 0x40, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x47, 0x39, 0xC0, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

/* "NFC考勤系统" 文字位图 106x18 (1bpp, 居中显示) */
static GUI_CONST_STORAGE unsigned char _acNFCText[] = {
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x03, 0x33, 0x00, 0x0F, 0x83, 0x0C, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xE7, 0xFB, 0x07, 0xF8, 0x03, 0x0C, 0x00,
   0x00, 0x00, 0x01, 0x9D, 0xFC, 0xF8, 0x19, 0xC3, 0x33, 0x00, 0x70, 0x06, 0x7F, 0xC0,
   0x00, 0x00, 0x01, 0xDD, 0x81, 0xDC, 0x1B, 0x83, 0xFF, 0xE0, 0xCF, 0x0F, 0xDC, 0x00,
   0x00, 0x00, 0x01, 0xDD, 0x81, 0x8F, 0xFF, 0xF7, 0xFB, 0x63, 0xFC, 0x0F, 0x98, 0x00,
   0x00, 0x00, 0x01, 0xFD, 0x81, 0x80, 0x0C, 0x06, 0xDB, 0x60, 0x70, 0x03, 0x33, 0x80,
   0x00, 0x00, 0x01, 0xFD, 0xF9, 0x80, 0x38, 0x07, 0xFB, 0x60, 0xC3, 0x03, 0x7F, 0xC0,
   0x00, 0x00, 0x01, 0xFD, 0x81, 0x80, 0xFF, 0xC0, 0xC3, 0x67, 0xFF, 0xC6, 0x7E, 0x00,
   0x00, 0x00, 0x01, 0xBD, 0x81, 0x8F, 0x98, 0x07, 0xFB, 0x60, 0x38, 0xCF, 0xDE, 0x00,
   0x00, 0x00, 0x01, 0xBD, 0x81, 0x9C, 0x3F, 0xC7, 0xFF, 0x60, 0x38, 0x00, 0x1E, 0x00,
   0x00, 0x00, 0x01, 0x9D, 0x81, 0xD8, 0x00, 0xC0, 0xC6, 0x63, 0x3B, 0x80, 0xFE, 0x00,
   0x00, 0x00, 0x01, 0x9D, 0x80, 0x70, 0x01, 0xC7, 0xFE, 0x66, 0x39, 0xCF, 0xB6, 0xC0,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x86, 0x0D, 0xC0, 0x70, 0x00, 0x67, 0xC0,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* "蒋英俊" 文字位图 48x15 (1bpp, 3字x16px, 跳过顶行) */
static GUI_CONST_STORAGE unsigned char _acJiangYingJun[] = {
   0x08, 0x20, 0x04, 0x40, 0x08, 0x40,
   0x7F, 0xFC, 0x7F, 0xFC, 0x08, 0x80,
   0x08, 0x20, 0x04, 0x40, 0x09, 0x10,
   0x00, 0x00, 0x01, 0x00, 0x13, 0xF8,
   0x08, 0x80, 0x1F, 0xF0, 0x10, 0x08,
   0x49, 0xF8, 0x11, 0x10, 0x31, 0x10,
   0x2A, 0x90, 0x11, 0x10, 0x52, 0x08,
   0x28, 0x60, 0x11, 0x10, 0x14, 0x84,
   0x09, 0x90, 0x7F, 0xFC, 0x10, 0xF0,
   0x1E, 0x10, 0x02, 0x80, 0x11, 0x10,
   0x2B, 0xFC, 0x04, 0x40, 0x12, 0xA0,
   0x49, 0x10, 0x18, 0x30, 0x10, 0x40,
   0x08, 0x90, 0x60, 0x0C, 0x11, 0xB0,
   0x08, 0x30, 0x00, 0x00, 0x16, 0x0C,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* "宋文斌" 文字位图 48x15 (1bpp, 3字x16px, 跳过顶行) */
static GUI_CONST_STORAGE unsigned char _acSongWenBin[] = {
   0x02, 0x00, 0x02, 0x00, 0x20, 0x10,
   0x01, 0x00, 0x01, 0x00, 0x11, 0xD8,
   0x7F, 0xFC, 0x01, 0x00, 0x00, 0x14,
   0x40, 0x04, 0x7F, 0xFC, 0x7C, 0x10,
   0x41, 0x04, 0x08, 0x20, 0x0B, 0xFC,
   0x01, 0x00, 0x08, 0x20, 0x08, 0x90,
   0x7F, 0xFC, 0x04, 0x40, 0x4A, 0x90,
   0x03, 0x80, 0x04, 0x40, 0x2A, 0xD0,
   0x05, 0x40, 0x02, 0x80, 0x12, 0x90,
   0x09, 0x20, 0x01, 0x00, 0x12, 0x90,
   0x11, 0x10, 0x02, 0x80, 0x2A, 0x94,
   0x61, 0x0C, 0x04, 0x40, 0x2A, 0xD4,
   0x01, 0x00, 0x18, 0x30, 0x47, 0x0C,
   0x01, 0x00, 0x60, 0x0C, 0x00, 0x04,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* "功能设计1" 文字位图 80x16 (1bpp, 16x16字体, 每字16px) */
static GUI_CONST_STORAGE unsigned char _acGongNengSheJi[] = {
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x60, 0x0C, 0x60, 0x18, 0x00, 0x08, 0x30, 0x00, 0x00,
   0x00, 0x60, 0x1A, 0x64, 0x19, 0xD8, 0x18, 0x30, 0x08, 0x00,
   0x7E, 0x60, 0x1F, 0x7E, 0x19, 0x98, 0x1C, 0x30, 0x38, 0x00,
   0x7E, 0x60, 0x33, 0x70, 0x19, 0x98, 0x08, 0x30, 0x08, 0x00,
   0x19, 0xF6, 0x7D, 0x64, 0x03, 0x9E, 0x00, 0x30, 0x08, 0x00,
   0x18, 0x66, 0x00, 0x7E, 0x7F, 0x1E, 0x7B, 0xFE, 0x08, 0x00,
   0x18, 0x66, 0x3B, 0x7C, 0x1A, 0xF8, 0x7B, 0xFE, 0x08, 0x00,
   0x18, 0x66, 0x33, 0x68, 0x1B, 0xF8, 0x18, 0x30, 0x08, 0x00,
   0x1B, 0x66, 0x3B, 0x6C, 0x1D, 0x98, 0x18, 0x30, 0x08, 0x00,
   0x3E, 0xE6, 0x33, 0x7C, 0x1F, 0xF8, 0x1A, 0x30, 0x08, 0x00,
   0x7C, 0xC6, 0x3B, 0x70, 0x1C, 0xF0, 0x1F, 0x30, 0x08, 0x00,
   0x61, 0xCE, 0x3B, 0x66, 0x3C, 0xF0, 0x1E, 0x30, 0x08, 0x00,
   0x07, 0xBE, 0x33, 0x66, 0x3B, 0xFE, 0x1C, 0x30, 0x7F, 0x00,
   0x0F, 0x1C, 0x37, 0x7E, 0x17, 0x9E, 0x10, 0x30, 0x00, 0x00,
   0x04, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x30, 0x00, 0x00,
};

/* ============================================================ */
/*                    函数声明                                   */
/* ============================================================ */

static void UI_DrawBitmap1bpp(const uint8_t *data, int x0, int y0, int w, int h);
static UI_State_t UI_HandleBoot(uint32_t bootStartTick);
static UI_State_t UI_HandleClock(KeyEvent_t *pKey);
static UI_State_t UI_HandleResult(KeyEvent_t *pKey, uint32_t stateEnterTick);
static UI_State_t UI_HandleTimeSet(KeyEvent_t *pKey);
static UI_State_t UI_HandleAdmin(KeyEvent_t *pKey, uint32_t stateEnterTick);
static void UI_ScrollWeatherText(int x0, int y0, int width);

/* ============================================================ */
/*                    GUI 任务                                   */
/* ============================================================ */

void UI_GuiTaskMain(void *argument)
{
  UI_State_t state = UI_STATE_BOOT;
  UI_State_t nextState;
  uint32_t stateEnterTick = 0;
  uint32_t bootStartTick;
  KeyEvent_t keyEvent;
  uint8_t hasKey;

  osEventFlagsWait(initEventId, 0x01, osFlagsWaitAny, osWaitForever);

  bootStartTick = osKernelGetTickCount();

  for(;;)
  {
    hasKey = (osMessageQueueGet(keyQueueHandle, &keyEvent, NULL, 0) == osOK);

    nextState = state;

    switch (state)
    {
      case UI_STATE_BOOT:
        nextState = UI_HandleBoot(bootStartTick);
        if (nextState != state)
          stateEnterTick = osKernelGetTickCount();
        break;
      case UI_STATE_CLOCK:
        if (g_cardEvent)
        {
          printf("GUI: card event -> RESULT\r\n");
          g_cardEvent = 0;
          nextState = UI_STATE_RESULT;
          stateEnterTick = osKernelGetTickCount();
        }
        else
        {
          nextState = UI_HandleClock(hasKey ? &keyEvent : NULL);
          if (nextState != state)
            stateEnterTick = osKernelGetTickCount();
        }
        break;
      case UI_STATE_RESULT:
        if (g_cardEvent)
        {
          /* 新卡事件: 刷新结果界面 */
          g_cardEvent = 0;
          stateEnterTick = osKernelGetTickCount();
        }
        nextState = UI_HandleResult(hasKey ? &keyEvent : NULL, stateEnterTick);
        if (nextState != state)
          stateEnterTick = osKernelGetTickCount();
        break;
      case UI_STATE_TIMESET:
        nextState = UI_HandleTimeSet(hasKey ? &keyEvent : NULL);
        if (nextState != state)
          stateEnterTick = osKernelGetTickCount();
        break;
      case UI_STATE_ADMIN:
        nextState = UI_HandleAdmin(hasKey ? &keyEvent : NULL, stateEnterTick);
        if (nextState != state)
          stateEnterTick = osKernelGetTickCount();
        break;
    }

    state = nextState;
    g_uiState = state;

    GUI_Update();
    osDelay(50);
  }
}

/* ============================================================ */
/*                    辅助函数                                   */
/* ============================================================ */

static void UI_DrawBitmap1bpp(const uint8_t *data, int x0, int y0, int w, int h)
{
  GUI_BITMAP bm;
  bm.XSize = w;
  bm.YSize = h;
  bm.BytesPerLine = (w + 7) / 8;
  bm.BitsPerPixel = 1;
  bm.pData = data;
  bm.pPal = NULL;
  GUI_DrawBitmap(&bm, x0, y0);
}

void UI_LoadConfig(void)
{
  W25QXX_Read((uint8_t*)&g_sysConfig, SYS_CONFIG_FLASH_ADDR, sizeof(SysConfig_t));
  if (g_sysConfig.magic != SYS_CONFIG_MAGIC)
  {
    g_sysConfig.magic = SYS_CONFIG_MAGIC;
    g_sysConfig.device_id = 1;
    g_sysConfig.term_mode = TERM_MODE_BOTH;
    g_sysConfig.reserved[0] = 0;
    g_sysConfig.reserved[1] = 0;
    UI_SaveConfig();
    printf("SysConfig: default written\r\n");
  }
}

void UI_SaveConfig(void)
{
  W25QXX_Erase_Sector(SYS_CONFIG_SECTOR);
  W25QXX_Write((uint8_t*)&g_sysConfig, SYS_CONFIG_FLASH_ADDR, sizeof(SysConfig_t));
  printf("SysConfig saved: dev=%d mode=%d\r\n", g_sysConfig.device_id, g_sysConfig.term_mode);
}

Attend_Status_t UI_ProcessAttendance(CardData_t *card, uint32_t *outDuration)
{
  Attend_Status_t status = ATTEND_INVALID;
  uint32_t now = osKernelGetTickCount();
  uint32_t elapsed;
  uint8_t sameCard;

  *outDuration = 0;

  if (card->header.card_type == 2)
  {
    return ATTEND_INVALID;
  }

  sameCard = (memcmp(g_attendRecord.last_cid, card->header.cid, 4) == 0) ? 1 : 0;

  switch (g_sysConfig.term_mode)
  {
    case TERM_MODE_IN:
      status = ATTEND_ENTRY;
      break;

    case TERM_MODE_OUT:
      status = ATTEND_EXIT;
      break;

    case TERM_MODE_BOTH:
      if (g_attendRecord.in_flag && sameCard)
      {
        status = ATTEND_EXIT;
        *outDuration = (now - g_attendRecord.last_tick) / 1000;
        g_attendRecord.in_flag = 0;
      }
      else
      {
        status = ATTEND_ENTRY;
        g_attendRecord.in_flag = 1;
      }

      if (sameCard)
      {
        elapsed = now - g_attendRecord.last_tick;
        if (elapsed < ATTEND_DUPLICATE_WINDOW_MS && g_attendRecord.last_status != ATTEND_EXIT)
        {
          status = ATTEND_DUPLICATE;
        }
      }
      break;
  }

  memcpy(g_attendRecord.last_cid, card->header.cid, 4);
  g_attendRecord.last_tick = now;
  g_attendRecord.last_status = status;

  printf("Attend: status=%d duration=%lus\r\n", status, *outDuration);

  return status;
}

/* ============================================================ */
/*                    状态处理函数                               */
/* ============================================================ */

static UI_State_t UI_HandleBoot(uint32_t bootStartTick)
{
  uint32_t elapsed = osKernelGetTickCount() - bootStartTick;

  GUI_Clear();

  if (elapsed < 1000)
  {
    /* 阶段1: 显示 HDU logo (64x64 居中) */
    UI_DrawBitmap1bpp(_acHDU, 32, 0, 64, 64);
  }
  else if (elapsed < 2000)
  {
    /* 阶段2: 显示 "NFC考勤系统" 文字 (106x18 居中) */
    UI_DrawBitmap1bpp(_acNFCText, 11, 23, 106, 18);
  }
  else if (elapsed < 3000)
  {
    /* 阶段3: 居中显示 "功能设计1" (80x16) */
    UI_DrawBitmap1bpp(_acGongNengSheJi, 24, 24, 80, 16);
  }
  else
  {
    /* 阶段4: 显示人员信息 (4行, 每行16px) */
    GUI_DispStringHCenterAt("23040730", 64, 0);
    UI_DrawBitmap1bpp(_acJiangYingJun, 40, 16, 48, 15);
    GUI_DispStringHCenterAt("23040734", 64, 32);
    UI_DrawBitmap1bpp(_acSongWenBin, 40, 48, 48, 15);
  }

  if (elapsed >= 4000)
  {
    return UI_STATE_CLOCK;
  }
  return UI_STATE_BOOT;
}

static UI_State_t UI_HandleClock(KeyEvent_t *pKey)
{
  BSP_RTC_DateTime_t dt;
  char buf[32];
  static const char *weekdays[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};

  if (pKey && pKey->key_index == 0 && (pKey->event & KEY_EVENT_LONG_PRESS))
  {
    return UI_STATE_TIMESET;
  }

  if (pKey && pKey->key_index == 4 && (pKey->event & KEY_EVENT_LONG_PRESS))
  {
    return UI_STATE_ADMIN;
  }

  BSP_RTC_GetDateTime(&dt);

  GUI_Clear();

  /* 左上角: 星期 */
  GUI_DispStringAt(weekdays[dt.weekday < 7 ? dt.weekday : 0], 0, 0);

  /* 右上角: 时间 (16px大字体, 手动绘制冒号) */
  {
    const GUI_FONT *prevFont = GUI_SetFont(&GUI_Font16_Full);
    int startX = 60;  /* HH: 20px + gap: 4px + MM: 20px + gap: 4px + SS: 20px = 68px, 128-68=60 */
    int y0 = 0;
    char seg[3];

    /* HH */
    seg[0] = '0' + dt.hour / 10;
    seg[1] = '0' + dt.hour % 10;
    seg[2] = '\0';
    GUI_DispStringAt(seg, startX, y0);

    /* 冒号 : (2个小方块) */
    GUI_FillRect(startX + 22, 5, startX + 23, 6);
    GUI_FillRect(startX + 22, 10, startX + 23, 11);

    /* MM */
    seg[0] = '0' + dt.minute / 10;
    seg[1] = '0' + dt.minute % 10;
    GUI_DispStringAt(seg, startX + 24, y0);

    /* 冒号 : */
    GUI_FillRect(startX + 46, 5, startX + 47, 6);
    GUI_FillRect(startX + 46, 10, startX + 47, 11);

    /* SS */
    seg[0] = '0' + dt.second / 10;
    seg[1] = '0' + dt.second % 10;
    GUI_DispStringAt(seg, startX + 48, y0);

    GUI_SetFont(prevFont);
  }

  /* 左下角: 日期 */
  snprintf(buf, sizeof(buf), "%04d/%02d/%02d", dt.year, dt.month, dt.day);
  GUI_DispStringAt(buf, 0, 56);

  /* 右下角: 温度 */
  {
    float temp = 0;
    if (osMutexAcquire(tempMutexHandle, 0) == osOK)
    {
      temp = g_temperature;
      osMutexRelease(tempMutexHandle);
    }
    if (temp < -40.0f || temp > 85.0f)
    {
      snprintf(buf, sizeof(buf), "--.-C");
    }
    else
    {
      int t10 = (int)(temp * 10);
      if (t10 < 0)
      {
        snprintf(buf, sizeof(buf), "-%d.%dC", (-t10) / 10, (-t10) % 10);
      }
      else
      {
        snprintf(buf, sizeof(buf), "%d.%dC", t10 / 10, t10 % 10);
      }
    }
    int w = GUI_GetStringDistX(buf);
    GUI_DispStringAt(buf, 128 - w, 56);
  }

  /* 读卡进度条 (中心位置) */
  if (g_scanProgress > 0)
  {
    int bar_x0 = 14, bar_y0 = 28, bar_w = 100, bar_h = 8;
    int fill_w = (bar_w - 2) * g_scanProgress / 100;

    GUI_DispStringHCenterAt("Reading...", 64, 18);

    /* 外框 */
    GUI_DrawRect(bar_x0, bar_y0, bar_x0 + bar_w - 1, bar_y0 + bar_h - 1);

    /* 填充 */
    if (fill_w > 0)
    {
      GUI_FillRect(bar_x0 + 1, bar_y0 + 1, bar_x0 + fill_w, bar_y0 + bar_h - 2);
    }
  }

  return UI_STATE_CLOCK;
}

static void UI_ScrollWeatherText(int x0, int y0, int width)
{
  const char *text = "天气数据";
  int textWidth = GUI_GetStringDistX(text);

  GUI_ClearRect(x0, y0, x0 + width - 1, y0 + 7);

  GUI_DispStringAt(text, x0 + s_weatherOffset, y0);

  s_weatherOffset -= 2;

  if (s_weatherOffset < -textWidth)
  {
    s_weatherOffset = width;
  }
}

static UI_State_t UI_HandleResult(KeyEvent_t *pKey, uint32_t stateEnterTick)
{
  char buf[32];
  const char *statusStr;
  uint32_t elapsed;
  uint8_t isImageCard = (g_resultCard.header.card_type == 1);
  uint8_t isAdminCard = (g_resultCard.header.card_type == 2);
  uint8_t infoX = isImageCard ? 48 : 24;  /* 图像卡: 右48; 普通卡: 居中24 */

  if (pKey != NULL)
  {
    return isAdminCard ? UI_STATE_ADMIN : UI_STATE_CLOCK;
  }

  elapsed = osKernelGetTickCount() - stateEnterTick;
  if (elapsed >= 3000)
  {
    return isAdminCard ? UI_STATE_ADMIN : UI_STATE_CLOCK;
  }

  GUI_Clear();

  if (isImageCard)
  {
    /* 图像卡: 左侧头像 + 右侧信息 */
    UI_DrawBitmap1bpp(g_resultCard.avatar, 0, 0, 48, 64);
    UI_DrawBitmap1bpp(g_resultCard.name_img, infoX, 0, 80, 16);
    UI_DrawBitmap1bpp(g_resultCard.dept_img, infoX, 16, 80, 16);
  }
  else
  {
    /* 普通卡/管理卡: 姓名在上居中, 部门在下居中 */
    UI_DrawBitmap1bpp(g_resultCard.name_img, infoX, 0, 80, 16);
    UI_DrawBitmap1bpp(g_resultCard.dept_img, infoX, 16, 80, 16);
  }

  /* 工号 SID */
  snprintf(buf, sizeof(buf), "SID:%02X%02X%02X%02X",
           g_resultCard.header.sid[0], g_resultCard.header.sid[1],
           g_resultCard.header.sid[2], g_resultCard.header.sid[3]);
  if (isImageCard)
    GUI_DispStringAt(buf, infoX, 34);
  else
    GUI_DispStringHCenterAt(buf, 64, 34);

  /* 时间 (刷卡时刻, 冻结显示) */
  snprintf(buf, sizeof(buf), "%02d:%02d:%02d", g_resultTime.hour, g_resultTime.minute, g_resultTime.second);
  if (isImageCard)
    GUI_DispStringAt(buf, infoX, 44);
  else
    GUI_DispStringHCenterAt(buf, 64, 44);

  /* 考勤状态 */
  if (isAdminCard)
  {
    statusStr = "Admin";
  }
  else
  {
    switch (g_resultStatus)
    {
      case ATTEND_ENTRY:     statusStr = "Entry";   break;
      case ATTEND_EXIT:      statusStr = "Exit";    break;
      case ATTEND_DUPLICATE: statusStr = "Dup";     break;
      default:               statusStr = "Invalid"; break;
    }
  }
  snprintf(buf, sizeof(buf), "Status:%s", statusStr);
  if (isImageCard)
    GUI_DispStringAt(buf, infoX, 54);
  else
    GUI_DispStringHCenterAt(buf, 64, 54);

  return UI_STATE_RESULT;
}

static UI_State_t UI_HandleTimeSet(KeyEvent_t *pKey)
{
  char buf[32];
  uint8_t daysInMonth;
  int cursorX = 0, cursorY = 0;

  if (!s_timeSetInited)
  {
    BSP_RTC_GetDateTime(&s_editTime);
    s_timeFieldIdx = 0;
    s_timeSetInited = 1;
  }

  if (pKey)
  {
    if (pKey->key_index == 0 &&
        (pKey->event & (KEY_EVENT_SHORT_PRESS | KEY_EVENT_REPEAT)))
    {
      s_timeFieldIdx = (s_timeFieldIdx + 1) % 6;
    }
    else if (pKey->key_index == 1 &&
             (pKey->event & (KEY_EVENT_SHORT_PRESS | KEY_EVENT_REPEAT)))
    {
      switch (s_timeFieldIdx)
      {
        case 0: s_editTime.year = (s_editTime.year >= 2099) ? 2000 : s_editTime.year + 1; break;
        case 1: s_editTime.month = (s_editTime.month >= 12) ? 1 : s_editTime.month + 1; break;
        case 2: daysInMonth = BSP_RTC_DaysInMonth(s_editTime.year, s_editTime.month);
                s_editTime.day = (s_editTime.day >= daysInMonth) ? 1 : s_editTime.day + 1; break;
        case 3: s_editTime.hour = (s_editTime.hour >= 23) ? 0 : s_editTime.hour + 1; break;
        case 4: s_editTime.minute = (s_editTime.minute >= 59) ? 0 : s_editTime.minute + 1; break;
        case 5: s_editTime.second = (s_editTime.second >= 59) ? 0 : s_editTime.second + 1; break;
      }
    }
    else if (pKey->key_index == 2 &&
             (pKey->event & (KEY_EVENT_SHORT_PRESS | KEY_EVENT_REPEAT)))
    {
      switch (s_timeFieldIdx)
      {
        case 0: s_editTime.year = (s_editTime.year <= 2000) ? 2099 : s_editTime.year - 1; break;
        case 1: s_editTime.month = (s_editTime.month <= 1) ? 12 : s_editTime.month - 1; break;
        case 2: daysInMonth = BSP_RTC_DaysInMonth(s_editTime.year, s_editTime.month);
                s_editTime.day = (s_editTime.day <= 1) ? daysInMonth : s_editTime.day - 1; break;
        case 3: s_editTime.hour = (s_editTime.hour == 0) ? 23 : s_editTime.hour - 1; break;
        case 4: s_editTime.minute = (s_editTime.minute == 0) ? 59 : s_editTime.minute - 1; break;
        case 5: s_editTime.second = (s_editTime.second == 0) ? 59 : s_editTime.second - 1; break;
      }
    }
    else if (pKey->key_index == 3 &&
             (pKey->event & KEY_EVENT_SHORT_PRESS))
    {
      s_editTime.weekday = BSP_RTC_CalcWeekday(s_editTime.year, s_editTime.month, s_editTime.day);
      BSP_RTC_SetDateTime(&s_editTime);
      s_timeSetInited = 0;
      return UI_STATE_CLOCK;
    }
  }

  GUI_Clear();
  GUI_DispStringHCenterAt("Set Time", 64, 0);

  snprintf(buf, sizeof(buf), "%04d/%02d/%02d",
           s_editTime.year, s_editTime.month, s_editTime.day);
  GUI_DispStringAt(buf, 16, 24);

  snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
           s_editTime.hour, s_editTime.minute, s_editTime.second);
  GUI_DispStringAt(buf, 32, 40);

  switch (s_timeFieldIdx)
  {
    case 0: cursorX = 16;          cursorY = 32; break;
    case 1: cursorX = 16 + 5*8;    cursorY = 32; break;
    case 2: cursorX = 16 + 8*8;    cursorY = 32; break;
    case 3: cursorX = 32;          cursorY = 48; break;
    case 4: cursorX = 32 + 3*8;    cursorY = 48; break;
    case 5: cursorX = 32 + 6*8;    cursorY = 48; break;
  }
  GUI_DrawHLine(cursorY, cursorX, cursorX + (s_timeFieldIdx == 0 ? 4*8 : 2*8) - 1);

  GUI_DispStringAt("K1:Sel K2:+ K3:- K4:Save", 0, 56);

  return UI_STATE_TIMESET;
}

static UI_State_t UI_HandleAdmin(KeyEvent_t *pKey, uint32_t stateEnterTick)
{
  char buf[32];
  const char *modeStr;
  uint32_t elapsed;

  elapsed = osKernelGetTickCount() - stateEnterTick;
  if (elapsed >= 120000)
  {
    s_adminInited = 0;
    return UI_STATE_CLOCK;
  }

  if (!s_adminInited)
  {
    s_adminItemIdx = 0;
    s_adminInited = 1;
  }

  if (pKey)
  {
    if (pKey->key_index == 0 &&
        (pKey->event & (KEY_EVENT_SHORT_PRESS | KEY_EVENT_REPEAT)))
    {
      s_adminItemIdx = (s_adminItemIdx + 1) % 2;
    }
    else if (pKey->key_index == 1 &&
             (pKey->event & (KEY_EVENT_SHORT_PRESS | KEY_EVENT_REPEAT)))
    {
      if (s_adminItemIdx == 0)
        g_sysConfig.device_id = (g_sysConfig.device_id == 255) ? 0 : g_sysConfig.device_id + 1;
      else
        g_sysConfig.term_mode = (g_sysConfig.term_mode >= TERM_MODE_BOTH) ? TERM_MODE_IN : g_sysConfig.term_mode + 1;
    }
    else if (pKey->key_index == 2 &&
             (pKey->event & (KEY_EVENT_SHORT_PRESS | KEY_EVENT_REPEAT)))
    {
      if (s_adminItemIdx == 0)
        g_sysConfig.device_id = (g_sysConfig.device_id == 0) ? 255 : g_sysConfig.device_id - 1;
      else
        g_sysConfig.term_mode = (g_sysConfig.term_mode == 0) ? TERM_MODE_BOTH : g_sysConfig.term_mode - 1;
    }
    else if (pKey->key_index == 3 &&
             (pKey->event & KEY_EVENT_SHORT_PRESS))
    {
      UI_SaveConfig();
      s_adminInited = 0;
      return UI_STATE_CLOCK;
    }
  }

  GUI_Clear();
  GUI_DispStringHCenterAt("Admin", 64, 0);

  snprintf(buf, sizeof(buf), "DevID: %d", g_sysConfig.device_id);
  GUI_DispStringAt(buf, 8, 16);
  if (s_adminItemIdx == 0)
    GUI_DrawRect(0, 15, 127, 24);

  switch (g_sysConfig.term_mode)
  {
    case TERM_MODE_IN:   modeStr = "IN";   break;
    case TERM_MODE_OUT:  modeStr = "OUT";  break;
    case TERM_MODE_BOTH: modeStr = "BOTH"; break;
    default:             modeStr = "?";    break;
  }
  snprintf(buf, sizeof(buf), "Mode: %s", modeStr);
  GUI_DispStringAt(buf, 8, 32);
  if (s_adminItemIdx == 1)
    GUI_DrawRect(0, 31, 127, 40);

  GUI_DispStringAt("K1:Sel K2:+ K3:- K4:Save", 0, 56);

  snprintf(buf, sizeof(buf), "T:%lus", (unsigned long)((120000 - elapsed) / 1000));
  GUI_DispStringAt(buf, 96, 0);

  return UI_STATE_ADMIN;
}
