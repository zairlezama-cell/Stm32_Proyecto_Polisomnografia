/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    App/app_ble.h
  * @author  MCD Application Team
  * @brief   Header for ble application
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef APP_BLE_H
#define APP_BLE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "hci_tl.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */


/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/

typedef enum
{
  APP_BLE_IDLE,
  APP_BLE_FAST_ADV,
  APP_BLE_LP_ADV,
  APP_BLE_SCAN,
  APP_BLE_LP_CONNECTING,
  APP_BLE_CONNECTED_SERVER,
  APP_BLE_CONNECTED_CLIENT,

  APP_BLE_DISCOVER_SERVICES,
  APP_BLE_DISCOVER_CHARACS,
  APP_BLE_DISCOVER_WRITE_DESC,
  APP_BLE_DISCOVER_NOTIFICATION_CHAR_DESC,
  APP_BLE_ENABLE_NOTIFICATION_DESC,
  APP_BLE_DISABLE_NOTIFICATION_DESC
} APP_BLE_ConnStatus_t;

/* USER CODE BEGIN ET */
typedef struct GlobalRing_t
{
	uint32_t GlobalRecordTime;
	uint8_t  GlobalRunStatus;
	uint8_t  GlobalSensorState;
	uint8_t  GlobalSpo2;
	uint8_t  GlobalPiX10;
	uint16_t GlobalPr;
	uint8_t  GlobalFlag;
	uint8_t  GlobalMotion;
	uint8_t  GlobalBatteryState;
	uint8_t  GlobalBatteryPercent;

}GlobalRing_t;


/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */
extern GlobalRing_t GlobalORing_t;
/* USER CODE END EC */

/* External variables --------------------------------------------------------*/
/* USER CODE BEGIN EV */

/* USER CODE END EV */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions ---------------------------------------------*/
void APP_BLE_Init(void);
APP_BLE_ConnStatus_t APP_BLE_Get_Client_Connection_Status(uint16_t Connection_Handle);

/* USER CODE BEGIN EF */
void O2Ring_SendPingTask(void);
void O2Ring_Poll(void);
void APP_BLE_O2Ring_Timer_Init(void);
void Task_ReadAccelerometer(void);
void APP_BLE_Acel_TImer_Init(void);
void APP_BLE_ReadAnalog(void);
void APP_BLE_AnalogTimer(void);
//void Start_Sensors_Timer(void);
void Audio_Process_Task(void);
/* USER CODE END EF */

#ifdef __cplusplus
}
#endif

#endif /*APP_BLE_H */
