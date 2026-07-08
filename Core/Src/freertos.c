/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "GUI.h"
#include "ds18B20.h"
#include "rc522.h"
#include "uart_drv.h"
#include "usart.h"
#include "key.h"
#include "led.h"
#include "bsp_rtc.h"
#include "w25qxx.h"
#include "ui_state_machine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* 类型定义已迁移到 ui_state_machine.h */
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* 宏定义已迁移到 ui_state_machine.h */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
/* 温度共享变量和互斥锁 */
float g_temperature = 0.0f;
osMutexId_t tempMutexHandle;

/* NFC卡片数据共享变量和互斥锁 */
static CardData_t g_cardData;
static osMutexId_t cardMutexHandle;

/* UART驱动实例 */
static UartDrv_t g_uart1Drv;

/* 初始化完成事件标志 (StartDefaultTask完成所有BSP初始化后置位, 其他任务等待) */
osEventFlagsId_t initEventId;

/* 按键配置 - K1~K4低电平有效, K5~K6高电平有效 */
static const Key_Config_t keyConfigs[] = {
    {K1_GPIO_Port, K1_Pin, KEY_ACTIVE_LOW},   /* K1: PE1 */
    {K2_GPIO_Port, K2_Pin, KEY_ACTIVE_LOW},   /* K2: PE2 */
    {K3_GPIO_Port, K3_Pin, KEY_ACTIVE_LOW},   /* K3: PE3 */
    {K4_GPIO_Port, K4_Pin, KEY_ACTIVE_LOW},   /* K4: PE4 */
    {K5_GPIO_Port, K5_Pin, KEY_ACTIVE_HIGH},  /* K5: PE5 */
    {K6_GPIO_Port, K6_Pin, KEY_ACTIVE_HIGH},  /* K6: PE6 */
};

/* LED配置 - L1~L7低电平点亮 (共阳极) */
static const Led_Config_t ledConfigs[] = {
    {L1_GPIO_Port, L1_Pin, LED_ON_LOW},  /* L1: PE8 */
    {L2_GPIO_Port, L2_Pin, LED_ON_LOW},  /* L2: PE9 */
    {L3_GPIO_Port, L3_Pin, LED_ON_LOW},  /* L3: PE10 */
    {L4_GPIO_Port, L4_Pin, LED_ON_LOW},  /* L4: PE11 */
    {L5_GPIO_Port, L5_Pin, LED_ON_LOW},  /* L5: PE12 */
    {L6_GPIO_Port, L6_Pin, LED_ON_LOW},  /* L6: PE13 */
    {L7_GPIO_Port, L7_Pin, LED_ON_LOW},  /* L7: PE14 */
};
/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for guiTask */
osThreadId_t guiTaskHandle;
const osThreadAttr_t guiTask_attributes = {
  .name = "guiTask",
  .stack_size = 2048 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for keyTask */
osThreadId_t keyTaskHandle;
const osThreadAttr_t keyTask_attributes = {
  .name = "keyTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for uartTask */
osThreadId_t uartTaskHandle;
const osThreadAttr_t uartTask_attributes = {
  .name = "uartTask",
  .stack_size = 1536 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for otherTask */
osThreadId_t otherTaskHandle;
const osThreadAttr_t otherTask_attributes = {
  .name = "otherTask",
  .stack_size = 768 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal,
};
/* Definitions for nfcTask */
osThreadId_t nfcTaskHandle;
const osThreadAttr_t nfcTask_attributes = {
  .name = "nfcTask",
  .stack_size = 768 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for myQueue01 */
osMessageQueueId_t myQueue01Handle;
const osMessageQueueAttr_t myQueue01_attributes = {
  .name = "myQueue01"
};
/* Definitions for myQueue04 */
osMessageQueueId_t myQueue04Handle;
const osMessageQueueAttr_t myQueue04_attributes = {
  .name = "myQueue04"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
static char NFC_ReadCardData(uint8_t *card_sn, uint8_t *default_key, CardData_t *outCard);
/* UI 状态机函数已迁移到 ui_state_machine.h */
/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);
void StartTaskGui(void *argument);
void StartTaskKey(void *argument);
void StartTaskUart(void *argument);
void StartTaskOther(void *argument);
void StartTaskNFC(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* 创建温度互斥锁 */
  tempMutexHandle = osMutexNew(NULL);
  /* 创建卡片数据互斥锁 */
  cardMutexHandle = osMutexNew(NULL);
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of myQueue01 */
  myQueue01Handle = osMessageQueueNew (8, 512, &myQueue01_attributes);

  /* creation of myQueue04 */
  myQueue04Handle = osMessageQueueNew (4, 1024, &myQueue04_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* 按键事件队列: 容量 16, 每项 sizeof(KeyEvent_t) */
  keyQueueHandle = osMessageQueueNew(16, sizeof(KeyEvent_t), NULL);
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* creation of guiTask */
  guiTaskHandle = osThreadNew(StartTaskGui, NULL, &guiTask_attributes);

  /* creation of keyTask */
  keyTaskHandle = osThreadNew(StartTaskKey, NULL, &keyTask_attributes);

  /* creation of uartTask */
  uartTaskHandle = osThreadNew(StartTaskUart, NULL, &uartTask_attributes);

  /* creation of otherTask */
  otherTaskHandle = osThreadNew(StartTaskOther, NULL, &otherTask_attributes);

  /* creation of nfcTask */
  nfcTaskHandle = osThreadNew(StartTaskNFC, NULL, &nfcTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* 创建初始化完成事件标志 (bit0=初始化完成) */
  initEventId = osEventFlagsNew(NULL);
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* 本任务仅用于集中初始化所有BSP驱动, 完成后结束自身 */

  /* 1. UART (最先, 因为后续初始化可能用printf) */
  UartDrv_Init(&g_uart1Drv, &huart1);
  UartDrv_SetDebugPort(&g_uart1Drv);
  printf("=== BSP Init Start ===\r\n");

  /* 2. LED */
  LED_Init(ledConfigs, 7);

  /* 3. Key */
  Key_Init(keyConfigs, 6);

  /* 4. DS18B20 温度传感器 */
  ds18b20_init();

  /* 5. W25Qxx Flash */
  W25QXX_Init();
  printf("W25QXX ID: 0x%04X\r\n", W25QXX_ReadID());

  /* 6. RTC (首次上电设置默认时间) */
  if (BSP_RTC_IsFirstPowerOn())
  {
    BSP_RTC_SetDateTime(&(BSP_RTC_DateTime_t){
      .year = 2026, .month = 1, .day = 1,
      .hour = 12, .minute = 0, .second = 0
    });
    BSP_RTC_MarkInitialized();
    printf("RTC first init\r\n");
  }

  /* 7. OLED 显示 */
  GUI_Init();
  GUI_Clear();
  GUI_DispStringHCenterAt("NFC Attend", 64, 0);
  GUI_DispStringHCenterAt("No Card", 64, 28);
  GUI_Update();

  /* 8. RC522 NFC */
  RC522_Platform_Init();

  /* 9. 初始化共享数据 */
  memset(&g_cardData, 0, sizeof(CardData_t));
  g_cardData.is_valid = 0;

  /* 10. 加载系统配置 (从 W25Qxx Flash) */
  UI_LoadConfig();
  printf("SysConfig: device=%d mode=%d\r\n", g_sysConfig.device_id, g_sysConfig.term_mode);

  /* 11. 清空考勤记录 (断电后重置) */
  memset(&g_attendRecord, 0, sizeof(AttendRecord_t));

  printf("=== BSP Init Done ===\r\n");

  /* 通知其他任务初始化已完成 */
  osEventFlagsSet(initEventId, 0x01);

  /* 结束自身 */
  osThreadExit();
  /* USER CODE END StartDefaultTask */
}

/* USER CODE BEGIN Header_StartTaskGui */
/**
* @brief Function implementing the guiTask thread.
*        实现已迁移到 ui_state_machine.c
*/
/* USER CODE END Header_StartTaskGui */
void StartTaskGui(void *argument)
{
  /* USER CODE BEGIN StartTaskGui */
  UI_GuiTaskMain(argument);
  /* USER CODE END StartTaskGui */
}

/* USER CODE BEGIN Header_StartTaskKey */
/**
* @brief Function implementing the keyTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskKey */
void StartTaskKey(void *argument)
{
  /* USER CODE BEGIN StartTaskKey */
  KeyEvent_t keyEvent;
  uint8_t i;

  /* 等待BSP初始化完成 */
  osEventFlagsWait(initEventId, 0x01, osFlagsWaitAny, osWaitForever);

  /* Infinite loop */
  for(;;)
  {
    /* 按键扫描 - 每10ms调用一次 */
    Key_Scan();

    /* 扫描所有按键, 编码事件发送到队列 */
    for (i = 0; i < 6; i++)
    {
      keyEvent.key_index = i;

      if (Key_IsShortPressed(i))
      {
        keyEvent.event = KEY_EVENT_SHORT_PRESS;
        osMessageQueuePut(keyQueueHandle, &keyEvent, 0, 0);
      }
      else if (Key_IsLongPressed(i))
      {
        keyEvent.event = KEY_EVENT_LONG_PRESS;
        osMessageQueuePut(keyQueueHandle, &keyEvent, 0, 0);
      }
      else if (Key_IsRepeat(i))
      {
        keyEvent.event = KEY_EVENT_REPEAT;
        osMessageQueuePut(keyQueueHandle, &keyEvent, 0, 0);
      }
    }

    osDelay(10);
  }
  /* USER CODE END StartTaskKey */
}

/* USER CODE BEGIN Header_StartTaskUart */
/**
* @brief Function implementing the uartTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskUart */
void StartTaskUart(void *argument)
{
  /* USER CODE BEGIN StartTaskUart */
  /* 等待BSP初始化完成 */
  osEventFlagsWait(initEventId, 0x01, osFlagsWaitAny, osWaitForever);

  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartTaskUart */
}

/* USER CODE BEGIN Header_StartTaskOther */
/**
* @brief Function implementing the otherTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskOther */
void StartTaskOther(void *argument)
{
  /* USER CODE BEGIN StartTaskOther */
  /* 等待BSP初始化完成 */
  osEventFlagsWait(initEventId, 0x01, osFlagsWaitAny, osWaitForever);

  /* Infinite loop */
  for(;;)
  {
    /* 读取温度 */
    float temp = ds18b20_read();

    /* 使用互斥锁保护共享变量 */
    if (osMutexAcquire(tempMutexHandle, osWaitForever) == osOK)
    {
      g_temperature = temp;
      osMutexRelease(tempMutexHandle);
    }

    /* 每1秒读取一次温度 */
    osDelay(1000);
  }
  /* USER CODE END StartTaskOther */
}

/* USER CODE BEGIN Header_StartTaskNFC */
/**
* @brief Function implementing the nfcTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskNFC */
void StartTaskNFC(void *argument)
{
  /* USER CODE BEGIN StartTaskNFC */
  uint8_t card_sn[4];
  uint8_t tagType[2];
  char status;
  uint8_t default_key[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};  /* 默认密钥 */
  uint8_t last_card_sn[4] = {0};  /* 上次读取的卡片序列号 */
  uint8_t card_present = 0;       /* 卡片是否存在标志 (0=无卡, 1=有卡) */
  uint8_t scan_fail_count = 0;    /* 连续扫描失败计数 */
  uint32_t scan_delay;            /* 动态扫描延时(ms) */
  uint8_t need_reread;            /* 是否需要重新读取(上次读取失败) */
  CardData_t tempCard;

  /* 等待BSP初始化完成 */
  osEventFlagsWait(initEventId, 0x01, osFlagsWaitAny, osWaitForever);

  /* Infinite loop */
  for(;;)
  {
    if (card_present == 0)
    {
      /* === 无卡状态: 使用REQALL寻卡, 10Hz扫描 === */
      scan_delay = 100;  /* 10Hz = 100ms */

      /* 寻卡 (REQALL/WUPA 能唤醒HALT状态的卡, 解决快速拿放检测不到的问题) */
      status = RC522_Request(RC522_PICC_REQALL, tagType);
      if (status == RC522_OK)
      {
        /* 防碰撞, 获取UID */
        status = RC522_Anticoll(card_sn);
        if (status == RC522_OK)
        {
          /* 选卡 */
          status = RC522_Select(card_sn);
          if (status == RC522_OK)
          {
            /* 新卡片, 记录序列号, 置位存在标志 */
            memcpy(last_card_sn, card_sn, 4);
            card_present = 1;
            scan_fail_count = 0;

            /* LED状态: L1=检测到卡 */
            LED_On(0);
            LED_Off(1);
            LED_Off(2);

            /* 打印卡片序列号一次 */
            printf("\r\n=== Card Detected ===\r\n");
            printf("Card SN: %02X%02X%02X%02X\r\n",
                   card_sn[0], card_sn[1], card_sn[2], card_sn[3]);

            /* 读取卡片数据 */
            NFC_ReadCardData(card_sn, default_key, &tempCard);

            /* 使用互斥锁更新共享变量 (OLED持续显示由GUI任务负责) */
            if (osMutexAcquire(cardMutexHandle, osWaitForever) == osOK)
            {
              memcpy(&g_cardData, &tempCard, sizeof(CardData_t));
              osMutexRelease(cardMutexHandle);
            }

            /* 仅在首次读取成功时触发考勤判断 (避免 Re-read 重复触发) */
            if (tempCard.is_valid)
            {
              /* LED: L2=普通卡(card_type==0), L3=图像卡(card_type>0) */
              if (tempCard.header.card_type == 0)
              {
                LED_On(1);
                LED_Off(2);
              }
              else
              {
                LED_Off(1);
                LED_On(2);
              }

              uint32_t duration = 0;
              Attend_Status_t attendStatus = UI_ProcessAttendance(&tempCard, &duration);
              memcpy(&g_resultCard, &tempCard, sizeof(CardData_t));
              g_resultStatus = attendStatus;
              g_resultDuration = duration;
              g_cardEvent = 1;
              BSP_RTC_GetDateTime(&g_resultTime);  /* 记录刷卡时刻 */
              printf("UI: card event set (status=%d)\r\n", attendStatus);
            }
            else
            {
              printf("UI: card invalid, no event\r\n");
            }

            /* 使卡休眠, 进入HALT状态 (后续用REQALL检测是否离开) */
            RC522_Halt();
          }
        }
      }
    }
    else
    {
      /* === 有卡状态: 使用REQALL检测卡是否还在, 5Hz扫描 === */
      scan_delay = 200;  /* 5Hz = 200ms */

      /* REQALL(WUPA) 能唤醒HALT状态的卡, 用于非阻塞检测卡是否还在 */
      status = RC522_Request(RC522_PICC_REQALL, tagType);
      if (status == RC522_OK)
      {
        /* 卡还在, 重置失败计数 */
        scan_fail_count = 0;

        /* 检查上次读取是否失败, 失败则重新读取 */
        need_reread = 0;
        if (osMutexAcquire(cardMutexHandle, osWaitForever) == osOK)
        {
          need_reread = (g_cardData.is_valid == 0);
          osMutexRelease(cardMutexHandle);
        }

        if (need_reread)
        {
          /* 上次读取失败, 重新防碰撞+选卡+读取 */
          printf("\r\n=== Re-read Card ===\r\n");
          status = RC522_Anticoll(card_sn);
          if (status == RC522_OK)
          {
            status = RC522_Select(card_sn);
            if (status == RC522_OK)
            {
              NFC_ReadCardData(card_sn, default_key, &tempCard);
              if (osMutexAcquire(cardMutexHandle, osWaitForever) == osOK)
              {
                memcpy(&g_cardData, &tempCard, sizeof(CardData_t));
                osMutexRelease(cardMutexHandle);
              }

              /* Re-read 成功后触发考勤事件 (首次读卡失败时的补救) */
              if (tempCard.is_valid)
              {
                /* LED: L2=普通卡, L3=图像卡 */
                if (tempCard.header.card_type == 0)
                {
                  LED_On(1); LED_Off(2);
                }
                else
                {
                  LED_Off(1); LED_On(2);
                }

                uint32_t duration = 0;
                Attend_Status_t attendStatus = UI_ProcessAttendance(&tempCard, &duration);
                memcpy(&g_resultCard, &tempCard, sizeof(CardData_t));
                g_resultStatus = attendStatus;
                g_resultDuration = duration;
                g_cardEvent = 1;
                BSP_RTC_GetDateTime(&g_resultTime);  /* 记录刷卡时刻 */
                printf("UI: re-read card event set (status=%d)\r\n", attendStatus);
              }
            }
          }
        }

        /* 再次Halt让卡回到HALT状态 */
        RC522_Halt();
      }
      else
      {
        /* 扫描失败, 增加失败计数 */
        scan_fail_count++;

        /* 连续2次失败才判定卡片离开 */
        if (scan_fail_count >= 2)
        {
          printf("\r\n=== Card Left ===\r\n");
          printf("Card SN: %02X%02X%02X%02X\r\n",
                 last_card_sn[0], last_card_sn[1],
                 last_card_sn[2], last_card_sn[3]);
          printf("==================\r\n\r\n");

          /* 清除上次卡号和存在标志 */
          memset(last_card_sn, 0, 4);
          card_present = 0;
          scan_fail_count = 0;
          g_scanProgress = 0;

          /* LED全部熄灭 */
          LED_Off(0);
          LED_Off(1);
          LED_Off(2);

          /* 清除共享卡片数据, OLED将显示"No Card" */
          if (osMutexAcquire(cardMutexHandle, osWaitForever) == osOK)
          {
            memset(&g_cardData, 0, sizeof(CardData_t));
            g_cardData.is_valid = 0;
            osMutexRelease(cardMutexHandle);
          }
        }
      }
    }

    /* 动态扫描频率: 无卡10Hz(100ms), 有卡5Hz(200ms) */
    osDelay(scan_delay);
  }
  /* USER CODE END StartTaskNFC */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/**
 * @brief 读取卡片所有数据(账户头/头像/姓名/部门)
 * @param card_sn     卡片序列号(4字节)
 * @param default_key 默认密钥(6字节)
 * @param outCard     输出的卡片数据结构
 * @retval RC522_OK 成功, 其他失败
 */
static char NFC_ReadCardData(uint8_t *card_sn, uint8_t *default_key, CardData_t *outCard)
{
  uint8_t block_data[16];
  uint8_t sector_idx, block_idx;
  uint16_t data_offset;
  char status;

  memset(outCard, 0, sizeof(CardData_t));
  memcpy(outCard->card_sn, card_sn, 4);

  g_scanProgress = 5;  /* 开始读取 */

  /* 认证扇区0 (块3是扇区0的密钥块) */
  status = RC522_AuthState(RC522_PICC_AUTHENT1A, 3, default_key, card_sn);
  if (status == RC522_OK)
  {
    /* 读取扇区0 块1 - 账户头 */
    status = RC522_ReadBlock(0, 1, block_data);
    if (status == RC522_OK)
    {
      memcpy(&outCard->header, block_data, 16);
      printf("CID: %02X%02X%02X%02X\r\n",
             outCard->header.cid[0], outCard->header.cid[1],
             outCard->header.cid[2], outCard->header.cid[3]);
      printf("SID: %02X%02X%02X%02X\r\n",
             outCard->header.sid[0], outCard->header.sid[1],
             outCard->header.sid[2], outCard->header.sid[3]);
      printf("Card Type: %d\r\n", outCard->header.card_type);
      printf("PTS: %02X%02X%02X%02X\r\n",
             outCard->header.pts[0], outCard->header.pts[1],
             outCard->header.pts[2], outCard->header.pts[3]);
      g_scanProgress = 10;  /* 头部读取完成 */
    }
    else
    {
      printf("Read Block 0-1 Failed\r\n");
    }
  }
  else
  {
    printf("Sector 0 Auth Failed\r\n");
  }

  /* 读取扇区1~8 块0~2 - 头像图像 (384字节) */
  data_offset = 0;
  for (sector_idx = 1; sector_idx <= 8 && status == RC522_OK; sector_idx++)
  {
    status = RC522_AuthState(RC522_PICC_AUTHENT1A,
                             (sector_idx * 4 + 3), default_key, card_sn);
    if (status != RC522_OK)
    {
      printf("Sector %d Auth Failed\r\n", sector_idx);
      break;
    }
    for (block_idx = 0; block_idx <= 2 && data_offset < 384; block_idx++)
    {
      status = RC522_ReadBlock(sector_idx, block_idx, block_data);
      if (status == RC522_OK)
      {
        memcpy(&outCard->avatar[data_offset], block_data, 16);
        data_offset += 16;
      }
    }
    g_scanProgress = 10 + sector_idx * 5;  /* 头像读取进度 15~50 */
  }
  printf("Avatar Read: %d bytes\r\n", data_offset);

  /* 读取扇区9~15 - 姓名图像(前10块160字节) + 部门图像(接下来10块160字节) */
  data_offset = 0;
  {
    uint16_t name_cnt = 0, dept_cnt = 0;
    for (sector_idx = 9; sector_idx <= 15 && status == RC522_OK; sector_idx++)
    {
      status = RC522_AuthState(RC522_PICC_AUTHENT1A,
                               (sector_idx * 4 + 3), default_key, card_sn);
      if (status != RC522_OK)
      {
        printf("Sector %d Auth Failed\r\n", sector_idx);
        break;
      }
      for (block_idx = 0; block_idx <= 2; block_idx++)
      {
        status = RC522_ReadBlock(sector_idx, block_idx, block_data);
        if (status == RC522_OK)
        {
          if (data_offset < 160)
          {
            memcpy(&outCard->name_img[data_offset], block_data, 16);
            name_cnt += 16;
          }
          else if (data_offset < 320)
          {
            memcpy(&outCard->dept_img[data_offset - 160], block_data, 16);
            dept_cnt += 16;
          }
          data_offset += 16;
        }
        if (data_offset >= 320)
      {
        break;
      }
    }
    g_scanProgress = 50 + (sector_idx - 8) * 8;  /* 姓名/部门读取进度 58~98 */
    if (data_offset >= 320)
    {
      break;
    }
  }
    printf("Name Image Read: %d bytes\r\n", name_cnt);
    printf("Dept Image Read: %d bytes\r\n", dept_cnt);
  }

  /* 数据有效性判定 */
  if (status != RC522_OK)
  {
    outCard->is_valid = 0;
    g_scanProgress = 0;
    printf("=== Read Failed! (status=%d) ===\r\n", status);
  }
  else
  {
    /* 调试: 打印账户头16字节原始数据 */
    uint8_t *hdr = (uint8_t *)&outCard->header;
    uint8_t i;
    printf("Header[16]: ");
    for (i = 0; i < 16; i++)
    {
      printf("%02X ", hdr[i]);
    }
    printf("\r\n");

    /* 1. 校验和验证 (前14字节累加和, 小端存储) */
#if NFC_CHECKSUM_VERIFY
    uint16_t calc_sum = 0;
    for (i = 0; i < 14; i++)
    {
      calc_sum += hdr[i];
    }
    uint16_t card_sum = ((uint16_t)outCard->header.checksum[1] << 8) |
                        outCard->header.checksum[0];
    printf("Checksum: calc=%04X card=%04X %s\r\n",
           calc_sum, card_sum, (calc_sum == card_sum) ? "OK" : "FAIL");

    if (calc_sum != card_sum)
    {
      outCard->is_valid = 0;
      printf("=> Invalid: Checksum Failed\r\n");
    }
    else
#endif
    /* 2. 卡类型异常 */
    if (outCard->header.card_type > 2)
    {
      outCard->is_valid = 0;
      printf("=> Invalid: Card Type %d out of range\r\n", outCard->header.card_type);
    }
    /* 3. 空白卡: 头部16字节全0 */
    else
    {
      uint8_t hdr_zero = 1;
      uint8_t nonzero_cnt = 0;
      for (i = 0; i < 16; i++)
      {
        if (hdr[i]) nonzero_cnt++;
      }
      hdr_zero = (nonzero_cnt == 0);
      printf("Header nonzero bytes: %d %s\r\n",
             nonzero_cnt, hdr_zero ? "(ALL ZERO)" : "(has data)");
      if (hdr_zero)
      {
        outCard->is_valid = 0;
        printf("=> Invalid: Blank Card\r\n");
      }
      else
      {
        outCard->is_valid = 1;
        g_scanProgress = 100;
        printf("=== Read Success! ===\r\n");
      }
    }
  }
  printf("=====================\r\n\r\n");

  return status;
}

/* USER CODE END Application */
