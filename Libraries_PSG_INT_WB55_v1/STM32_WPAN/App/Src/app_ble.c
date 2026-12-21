/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    App/app_ble.c
  * @author  MCD Application Team
  * @brief   BLE Application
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
#include "app_ble.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "main.h"
#include "dbg_trace.h"
#include "ble.h"
#include "stm32_seq.h"
#include "shci.h"
#include "stm32_lpm.h"
#include "otp.h"
#include "p2p_client_app.h"
#include "CofigAcel.h"
#include "audio_processing.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/

/**
 * security parameters structure
 */
typedef struct _tSecurityParams
{
  /**
   * IO capability of the device
   */
  uint8_t ioCapability;

  /**
   * Authentication requirement of the device
   * Man In the Middle protection required?
   */
  uint8_t mitm_mode;

  /**
   * bonding mode of the device
   */
  uint8_t bonding_mode;

  /**
   * this variable indicates whether to use a fixed pin
   * during the pairing process or a passkey has to be
   * requested to the application during the pairing process
   * 0 implies use fixed pin and 1 implies request for passkey
   */
  uint8_t Use_Fixed_Pin;

  /**
   * minimum encryption key size requirement
   */
  uint8_t encryptionKeySizeMin;

  /**
   * maximum encryption key size requirement
   */
  uint8_t encryptionKeySizeMax;

  /**
   * fixed pin to be used in the pairing process if
   * Use_Fixed_Pin is set to 1
   */
  uint32_t Fixed_Pin;

  /**
   * this flag indicates whether the host has to initiate
   * the security, wait for pairing or does not have any security
   * requirements.
   * 0x00 : no security required
   * 0x01 : host should initiate security by sending the slave security
   *        request command
   * 0x02 : host need not send the clave security request but it
   * has to wait for paiirng to complete before doing any other
   * processing
   */
  uint8_t initiateSecurity;
} tSecurityParams;

/**
 * global context
 * contains the variables common to all
 * services
 */
typedef struct _tBLEProfileGlobalContext
{
  /**
   * security requirements of the host
   */
  tSecurityParams bleSecurityParam;

  /**
   * gap service handle
   */
  uint16_t gapServiceHandle;

  /**
   * device name characteristic handle
   */
  uint16_t devNameCharHandle;

  /**
   * appearance characteristic handle
   */
  uint16_t appearanceCharHandle;

  /**
   * connection handle of the current active connection
   * When not in connection, the handle is set to 0xFFFF
   */
  uint16_t connectionHandle;

  /**
   * length of the UUID list to be used while advertising
   */
  uint8_t advtServUUIDlen;

  /**
   * the UUID list to be used while advertising
   */
  uint8_t advtServUUID[100];
} BleGlobalContext_t;

typedef struct
{
  BleGlobalContext_t BleApplicationContext_legacy;
  APP_BLE_ConnStatus_t Device_Connection_Status;
  uint8_t SwitchOffGPIO_timer_Id;
  uint8_t DeviceServerFound;
} BleApplicationContext_t;

#if OOB_DEMO != 0
typedef struct
{
  uint8_t  Identifier;
  uint16_t L2CAP_Length;
  uint16_t Interval_Min;
  uint16_t Interval_Max;
  uint16_t Latency;
  uint16_t Timeout_Multiplier;
} APP_BLE_p2p_Conn_Update_req_t;
#endif

/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private defines -----------------------------------------------------------*/
#define APPBLE_GAP_DEVICE_NAME_LENGTH 7
#define BD_ADDR_SIZE_LOCAL    6

/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macros ------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
PLACE_IN_SECTION("MB_MEM1") ALIGN(4) static TL_CmdPacket_t BleCmdBuffer;

static const uint8_t a_MBdAddr[BD_ADDR_SIZE_LOCAL] =
{
  (uint8_t)((CFG_ADV_BD_ADDRESS & 0x0000000000FF)),
  (uint8_t)((CFG_ADV_BD_ADDRESS & 0x00000000FF00) >> 8),
  (uint8_t)((CFG_ADV_BD_ADDRESS & 0x000000FF0000) >> 16),
  (uint8_t)((CFG_ADV_BD_ADDRESS & 0x0000FF000000) >> 24),
  (uint8_t)((CFG_ADV_BD_ADDRESS & 0x00FF00000000) >> 32),
  (uint8_t)((CFG_ADV_BD_ADDRESS & 0xFF0000000000) >> 40)
};

static uint8_t a_BdAddrUdn[BD_ADDR_SIZE_LOCAL];
/**
*   Identity root key used to derive IRK and DHK(Legacy)
*/
static const uint8_t a_BLE_CfgIrValue[16] = CFG_BLE_IR;

/**
* Encryption root key used to derive LTK(Legacy) and CSRK
*/
static const uint8_t a_BLE_CfgErValue[16] = CFG_BLE_ER;

tBDAddr SERVER_REMOTE_BDADDR;
uint8_t SERVER_REMOTE_ADDR_TYPE;

P2PC_APP_ConnHandle_Not_evt_t handleNotification;

static BleApplicationContext_t BleApplicationContext;

#if OOB_DEMO != 0
APP_BLE_p2p_Conn_Update_req_t APP_BLE_p2p_Conn_Update_req;
#endif

/* USER CODE BEGIN PV */

static uint8_t Target_BdAddr[6];
static uint8_t Target_BdAddr_Type;
//static uint8_t Scan_Timeout_Timer_Id;
static uint8_t Timer_O2Ring_Poll_Id;
static uint8_t Timer_Acc_Id;
static uint8_t Timer_Analog_Id;
extern int8_t Posicion;
extern SPI_HandleTypeDef hspi2;
extern ADC_HandleTypeDef hadc1;
extern uint32_t adc_buff[3];
extern SnoreMicrophone_t mic1_PSG;
/* USER CODE END PV */


/* Private function prototypes -----------------------------------------------*/
static void BLE_UserEvtRx(void * pPayload);
static void BLE_StatusNot(HCI_TL_CmdStatus_t status);
static void Ble_Tl_Init(void);
static void Ble_Hci_Gap_Gatt_Init(void);
static const uint8_t* BleGetBdAddress(void);
static void Scan_Request(void);
static void Connect_Request(void);
static void Switch_OFF_GPIO(void);
static void Task_StartBleConn(void);
/* USER CODE BEGIN PFP */
/* USER CODE BEGIN PV */



#define O2RING_WRITE_HANDLE   0x0027
#define O2RING_NOTIFY_HANDLE  0x0029
#define O2RING_CCCD_HANDLE    0x002A
#define O2RING_HEADER_TOTAL_LEN 26

typedef enum {
    O2RING_STATE_IDLE,
    O2RING_STATE_WAIT_CCCD_RESP,
    O2RING_STATE_WAIT_MTU,
    O2RING_STATE_STEP_INIT,
    O2RING_STATE_STREAMING
} O2Ring_State_t;




 O2Ring_State_t o2ring_state = O2RING_STATE_IDLE;
static uint32_t last_cmd_tick = 0;
static uint8_t  o2ring_pkg_no = 0;

 GlobalRing_t GlobalORing_t;

/* ===================== Buffer de ensamblado de paquetes ===================== */
/* Las notificaciones llegan fragmentadas (MTU ~156-247 bytes,
   el paquete completo puede llegar a ~220 bytes en 2 trozos) */
#define O2RING_RX_BUF_SIZE  260

static uint16_t o2ring_rx_len = 0;
static uint8_t o2ring_rx_buf[O2RING_RX_BUF_SIZE];

/* ===================== Estructura de datos parseados ===================== */
typedef struct {
    uint8_t  seq;
    uint8_t  spo2;
    uint8_t  pi_x10;
    uint8_t  hr_bpm;
    uint8_t  motion_flag;
    uint16_t waveform_len;
    uint8_t  waveform[256];
} O2RingS_Packet_t;

uint8_t  Globalspo2;
uint16_t Globalpr;
const uint8_t *GlobalWaveform;
 //uint8_t FlagDato = 0;
//char GlobalWaveformStr[512];

/* Agrega esta línea antes de la línea 319 */
static uint16_t O2Ring_BuildCommand(uint8_t cmd, uint8_t *out_buf);
static void O2RingS_HandleNotifyChunk(const uint8_t *data, uint16_t len);
static void O2Ring_RequestRealtimeData(void);
//static void O2Ring_SendWaveformToUART(const uint8_t *waveform, uint16_t len);
//static void O2Ring_ProcessWaveformForCloud(const uint8_t *waveform, uint16_t len);
/* USER CODE END PFP */

/* External variables --------------------------------------------------------*/

/* USER CODE BEGIN EV */

/* USER CODE END EV */

/* Functions Definition ------------------------------------------------------*/
void APP_BLE_Init(void)
{
  SHCI_CmdStatus_t status;
  tBleStatus ret = BLE_STATUS_INVALID_PARAMS;
  /* USER CODE BEGIN APP_BLE_Init_1 */
  UTIL_SEQ_RegTask(1 << CFG_TASK_START_BLE_CONN_ID, 0, Task_StartBleConn);
  /* USER CODE END APP_BLE_Init_1 */
  SHCI_C2_Ble_Init_Cmd_Packet_t ble_init_cmd_packet =
  {
    {{0,0,0}},                          /**< Header unused */
    {0,                                 /** pBleBufferAddress not used */
     0,                                 /** BleBufferSize not used */
     CFG_BLE_NUM_GATT_ATTRIBUTES,
     CFG_BLE_NUM_GATT_SERVICES,
     CFG_BLE_ATT_VALUE_ARRAY_SIZE,
     CFG_BLE_NUM_LINK,
     CFG_BLE_DATA_LENGTH_EXTENSION,
     CFG_BLE_PREPARE_WRITE_LIST_SIZE,
     CFG_BLE_MBLOCK_COUNT,
     CFG_BLE_MAX_ATT_MTU,
     CFG_BLE_PERIPHERAL_SCA,
     CFG_BLE_CENTRAL_SCA,
     CFG_BLE_LS_SOURCE,
     CFG_BLE_MAX_CONN_EVENT_LENGTH,
     CFG_BLE_HSE_STARTUP_TIME,
     CFG_BLE_VITERBI_MODE,
     CFG_BLE_OPTIONS,
     0,
     CFG_BLE_MAX_COC_INITIATOR_NBR,
     CFG_BLE_MIN_TX_POWER,
     CFG_BLE_MAX_TX_POWER,
     CFG_BLE_RX_MODEL_CONFIG,
     CFG_BLE_MAX_ADV_SET_NBR,
     CFG_BLE_MAX_ADV_DATA_LEN,
     CFG_BLE_TX_PATH_COMPENS,
     CFG_BLE_RX_PATH_COMPENS,
     CFG_BLE_CORE_VERSION,
     CFG_BLE_OPTIONS_EXT,
	 CFG_BLE_MAX_ADD_EATT_BEARERS
    }
  };

  /**
   * Initialize Ble Transport Layer
   */
  Ble_Tl_Init();

  /**
   * Do not allow standby in the application
   */
  UTIL_LPM_SetOffMode(1 << CFG_LPM_APP_BLE, UTIL_LPM_DISABLE);

  /**
   * Register the hci transport layer to handle BLE User Asynchronous Events
   */
  UTIL_SEQ_RegTask(1<<CFG_TASK_HCI_ASYNCH_EVT_ID, UTIL_SEQ_RFU, hci_user_evt_proc);

  /**
   * Starts the BLE Stack on CPU2
   */
  status = SHCI_C2_BLE_Init(&ble_init_cmd_packet);
  if (status != SHCI_Success)
  {
    APP_DBG_MSG("  Fail   : SHCI_C2_BLE_Init command, result: 0x%02x\n\r", status);
    /* if you are here, maybe CPU2 doesn't contain STM32WB_Copro_Wireless_Binaries, see Release_Notes.html */
    Error_Handler();
  }
  else
  {
    APP_DBG_MSG("  Success: SHCI_C2_BLE_Init command\n\r");
  }

  /**
   * Initialization of HCI & GATT & GAP layer
   */
  Ble_Hci_Gap_Gatt_Init();

  /**
   * Initialization of the BLE Services
   */
  SVCCTL_Init();

  /**
   * From here, all initialization are BLE application specific
   */
  UTIL_SEQ_RegTask(1<<CFG_TASK_START_SCAN_ID, UTIL_SEQ_RFU, Scan_Request);
  UTIL_SEQ_RegTask(1<<CFG_TASK_CONN_DEV_1_ID, UTIL_SEQ_RFU, Connect_Request);

  /**
   * Initialization of the BLE App Context
   */
  BleApplicationContext.Device_Connection_Status = APP_BLE_IDLE;

  /*Radio mask Activity*/
#if (OOB_DEMO != 0)
  ret = aci_hal_set_radio_activity_mask(0x0020);
  if (ret != BLE_STATUS_SUCCESS)
  {
    APP_DBG_MSG("  Fail   : aci_hal_set_radio_activity_mask command, result: 0x%x \n\r", ret);
  }
  else
  {
    APP_DBG_MSG("  Success: aci_hal_set_radio_activity_mask command\n\r");
  }
  APP_DBG_MSG("\n");
#endif
  /**
   * Initialize P2P Client Application
   */
  P2PC_APP_Init();

  /* USER CODE BEGIN APP_BLE_Init_3 */

  /* USER CODE END APP_BLE_Init_3 */

#if (OOB_DEMO != 0)
  HW_TS_Create(CFG_TIM_PROC_ID_ISR, &(BleApplicationContext.SwitchOffGPIO_timer_Id), hw_ts_SingleShot, Switch_OFF_GPIO);
#endif

#if (OOB_DEMO == 0)
  /**
   * Start scanning
   */
  UTIL_SEQ_SetTask(1 << CFG_TASK_START_SCAN_ID, CFG_SCH_PRIO_0);
#endif
  /* USER CODE BEGIN APP_BLE_Init_2 */

  printf("\r\n--- Iniciando escaneo BLE con STM32WB55 ---\r\n");

  // Reutilizamos 'ret' sin poner 'tBleStatus' al inicio
  ret = aci_gap_start_general_discovery_proc(
      0x00A0, // Scan Interval (100 ms)
      0x0050, // Scan Window (50 ms)
      0x00,   // Public Address
      0x00    // No Filter Policy
  );

  if (ret == BLE_STATUS_SUCCESS) {
      printf("Buscando dispositivos BLE en el aire...\r\n");
  } else {
      printf("Error al iniciar escaneo: 0x%02X\r\n", ret);
  }

  /* USER CODE END APP_BLE_Init_2 */
  return;
}

SVCCTL_UserEvtFlowStatus_t SVCCTL_App_Notification(void *pckt)
{
  hci_event_pckt *event_pckt;
  evt_le_meta_event *meta_evt;
  hci_le_connection_complete_event_rp0 * connection_complete_event;
  evt_blecore_aci *blecore_evt;
  hci_le_advertising_report_event_rp0 * le_advertising_event;

  event_pckt = (hci_event_pckt*) ((hci_uart_pckt *) pckt)->data;
  hci_disconnection_complete_event_rp0 *cc = (void *) event_pckt->data;

  switch (event_pckt->evt)
  {



    case HCI_VENDOR_SPECIFIC_DEBUG_EVT_CODE:
      {
        blecore_evt = (evt_blecore_aci*) event_pckt->data;

//        printf("[ACI EVT]: 0x%04X\r\n", blecore_evt->ecode);

        switch (blecore_evt->ecode)
        {


        case ACI_GATT_NOTIFICATION_VSEVT_CODE:
        {
            aci_gatt_notification_event_rp0 *notif_evt = (aci_gatt_notification_event_rp0 *)blecore_evt->data;

//            printf("\r\n[O2RING DATA 0x%04X] (%d bytes): ", notif_evt->Attribute_Handle, notif_evt->Attribute_Value_Length);
//            for (uint8_t i = 0; i < notif_evt->Attribute_Value_Length; i++) {
//                printf("%02X ", notif_evt->Attribute_Value[i]);
//            }
//            printf("\r\n");

            if (notif_evt->Attribute_Handle == O2RING_NOTIFY_HANDLE) {
                O2RingS_HandleNotifyChunk(notif_evt->Attribute_Value, notif_evt->Attribute_Value_Length);
                //FlagDato = 1;
            }
            fflush(stdout);
            break;
        }

          /* =========================================================*/

                  case ACI_GATT_PROC_COMPLETE_VSEVT_CODE:
                  {
                      if (o2ring_state == O2RING_STATE_WAIT_CCCD_RESP)
                      {
                          printf("[Línea 369] CCCD Confirmado por el anillo!\r\n");

                          // Paso 2 de Wireshark: Solicitar MTU
                          printf("[Línea 370] Solicitando MTU Exchange...\r\n");
                          aci_gatt_exchange_config(
                              BleApplicationContext.BleApplicationContext_legacy.connectionHandle
                          );

                          // Esperar la respuesta de MTU para pasar a STEP_INIT
                          o2ring_state = O2RING_STATE_WAIT_MTU;
                          last_cmd_tick = HAL_GetTick();
                          fflush(stdout);
                      }
                      break;
                  }


           /* 3. RESPUESTA DE MTU Y DISCOVERY DE SERVICIO
          / * ========================================================= */
        case ACI_ATT_EXCHANGE_MTU_RESP_VSEVT_CODE:
        {
            aci_att_exchange_mtu_resp_event_rp0 *mtu_evt = (aci_att_exchange_mtu_resp_event_rp0 *)blecore_evt->data;
            printf(">> MTU actualizado a: %d bytes\r\n", mtu_evt->Server_RX_MTU);

            printf("[STEP_INIT] Enviando primer comando de streaming (CMD 0x04)...\r\n");
            O2Ring_RequestRealtimeData();

            o2ring_state = O2RING_STATE_STREAMING;
            last_cmd_tick = HAL_GetTick();

            fflush(stdout);
            break;
        }

          /* =========================================================
           * 4. MANEJO DE ERRORES ATT
           * ========================================================= */
          case ACI_GATT_ERROR_RESP_VSEVT_CODE:
          {
              aci_gatt_error_resp_event_rp0 *err_evt = (aci_gatt_error_resp_event_rp0 *)blecore_evt->data;
              printf("[ATT ERROR] Command Opcode: 0x%02X | Handle intentado: 0x%04X | Error Code: 0x%02X\r\n",
                     err_evt->Req_Opcode, err_evt->Attribute_Handle, err_evt->Error_Code);
              fflush(stdout);
              break;
          }

          case ACI_ATT_FIND_BY_TYPE_VALUE_RESP_VSEVT_CODE:
          case ACI_GATT_ATTRIBUTE_MODIFIED_VSEVT_CODE:
          case ACI_GATT_WRITE_PERMIT_REQ_VSEVT_CODE:
              break;

          case ACI_GATT_INDICATION_VSEVT_CODE:
          {
              aci_gatt_indication_event_rp0 *ind = (void *)blecore_evt->data;
              aci_gatt_confirm_indication(ind->Connection_Handle);
              break;
          }

          case ACI_GAP_PROC_COMPLETE_VSEVT_CODE:
          {
              aci_gap_proc_complete_event_rp0 *gap_evt_proc_complete = (void*) blecore_evt->data;
              if (gap_evt_proc_complete->Procedure_Code == GAP_GENERAL_DISCOVERY_PROC
                  && gap_evt_proc_complete->Status == 0x00)
              {
                if (BleApplicationContext.DeviceServerFound == 0x01 &&
                    BleApplicationContext.Device_Connection_Status != APP_BLE_CONNECTED_CLIENT)
                {
                  UTIL_SEQ_SetTask(1 << CFG_TASK_CONN_DEV_1_ID, CFG_SCH_PRIO_0);
                }
              }
              break;
          }

          default:
              // Muestra cualquier evento no atrapado del coprocesador M0+
              // printf("ACI Event Unhandled: 0x%04X\r\n", blecore_evt->ecode);
              break;
        }
      }
      break;

    /* =========================================================
     * EVENTOS DE CONEXIÓN Y DESCONEXIÓN GAP/HCI
     * ========================================================= */
    case HCI_DISCONNECTION_COMPLETE_EVT_CODE:
      {
        o2ring_state = O2RING_STATE_IDLE;
        o2ring_rx_len = 0;

        if (cc->Connection_Handle == BleApplicationContext.BleApplicationContext_legacy.connectionHandle)
        {
          BleApplicationContext.BleApplicationContext_legacy.connectionHandle = 0;
          BleApplicationContext.Device_Connection_Status = APP_BLE_IDLE;
          printf("\r\n** DESCONEXION **\r\n");
          HAL_GPIO_WritePin(GPIOB, RED_LED_Pin, 0);
        }
      }
      break;

    case HCI_LE_META_EVT_CODE:
      {
        meta_evt = (evt_le_meta_event*) event_pckt->data;


        switch (meta_evt->subevent)
        {
        case HCI_LE_CONNECTION_COMPLETE_SUBEVT_CODE:
                  {
                      printf("\r\n¡CONEXIÓN BLE ESTABLECIDA!\r\n");

                      HAL_GPIO_WritePin(GPIOB, RED_LED_Pin, 1);
                      connection_complete_event = (hci_le_connection_complete_event_rp0 *) meta_evt->data;
                      BleApplicationContext.BleApplicationContext_legacy.connectionHandle =
                          connection_complete_event->Connection_Handle;
                      BleApplicationContext.Device_Connection_Status = APP_BLE_CONNECTED_CLIENT;

                      // Paso 1 de Wireshark: Escribir Write Request al CCCD (0x002A)
                      printf("[Línea 367] Suscribiendo a CCCD 0x002A...\r\n");
                      uint8_t cccd_val[2] = {0x01, 0x00};

                      aci_gatt_write_char_value(
                          BleApplicationContext.BleApplicationContext_legacy.connectionHandle,
                          0x002A,
                          sizeof(cccd_val),
                          cccd_val
                      );

                      o2ring_state = O2RING_STATE_WAIT_CCCD_RESP;
                      fflush(stdout);
                      break;
                  }

        case HCI_LE_ADVERTISING_REPORT_SUBEVT_CODE:
                {
                    le_advertising_event = (hci_le_advertising_report_event_rp0 *) meta_evt->data;

                    uint8_t target_mac[6] = {0x76, 0x83, 0xC9, 0x0C, 0xC6, 0xE7};

                    if (memcmp(le_advertising_event->Advertising_Report[0].Address, target_mac, 6) == 0)
                    {
//
                        if (BleApplicationContext.Device_Connection_Status == APP_BLE_IDLE)
                        {
                            BleApplicationContext.Device_Connection_Status = APP_BLE_LP_CONNECTING;
                            printf("\r\n¡O2Ring Encontrado! Cancelando escaneo...\r\n");

                            /* Guardar la MAC y el tipo en las variables estáticas */
                            memcpy(Target_BdAddr, target_mac, 6);
                            Target_BdAddr_Type = le_advertising_event->Advertising_Report[0].Address_Type;

                            /* 1. Detener el proceso de escaneo */
                            aci_gap_terminate_gap_proc(0x02);

                            /* 2. Programar la tarea de conexión usando la prioridad correcta CFG_SCH_PRIO_0 */
                            UTIL_SEQ_SetTask(1 << CFG_TASK_START_BLE_CONN_ID, CFG_SCH_PRIO_0);
                        }
                    }
                    break;
                }

          default:
            break;
        }
      }
      break;

    default:
      break;
  }

  return (SVCCTL_UserEvtFlowEnable);
}


APP_BLE_ConnStatus_t APP_BLE_Get_Client_Connection_Status(uint16_t Connection_Handle)
{
  if (BleApplicationContext.BleApplicationContext_legacy.connectionHandle == Connection_Handle)
  {
    return BleApplicationContext.Device_Connection_Status;
  }
  return APP_BLE_IDLE;
}
/* USER CODE BEGIN FD */

/* USER CODE END FD */
/*************************************************************
 *
 * LOCAL FUNCTIONS
 *
 *************************************************************/
static void Ble_Tl_Init(void)
{
  HCI_TL_HciInitConf_t Hci_Tl_Init_Conf;

  Hci_Tl_Init_Conf.p_cmdbuffer = (uint8_t*)&BleCmdBuffer;
  Hci_Tl_Init_Conf.StatusNotCallBack = BLE_StatusNot;
  hci_init(BLE_UserEvtRx, (void*) &Hci_Tl_Init_Conf);

  return;
}

static void Ble_Hci_Gap_Gatt_Init(void)
{
  uint8_t role;
  uint16_t gap_service_handle, gap_dev_name_char_handle, gap_appearance_char_handle;
  const uint8_t *p_bd_addr;

  uint16_t a_appearance[1] = { BLE_CFG_GAP_APPEARANCE };
  tBleStatus ret = BLE_STATUS_INVALID_PARAMS;

  APP_DBG_MSG("==>> Start Ble_Hci_Gap_Gatt_Init function\n");

  /**
   * Initialize HCI layer
   */
  /*HCI Reset to synchronise BLE Stack*/
  ret = hci_reset();
  if (ret != BLE_STATUS_SUCCESS)
  {
    APP_DBG_MSG("  Fail   : hci_reset command, result: 0x%x \n", ret);
  }
  else
  {
    APP_DBG_MSG("  Success: hci_reset command\n");
  }

  /**
   * Write the BD Address
   */
  p_bd_addr = BleGetBdAddress();
  ret = aci_hal_write_config_data(CONFIG_DATA_PUBLIC_ADDRESS_OFFSET, CONFIG_DATA_PUBLIC_ADDRESS_LEN, (uint8_t*) p_bd_addr);
  if (ret != BLE_STATUS_SUCCESS)
  {
    APP_DBG_MSG("  Fail   : aci_hal_write_config_data command - CONFIG_DATA_PUBLIC_ADDRESS_OFFSET, result: 0x%x \n", ret);
  }
   else
   {
    APP_DBG_MSG("  Success: aci_hal_write_config_data command - CONFIG_DATA_PUBLIC_ADDRESS_OFFSET\n");
    APP_DBG_MSG("  Public Bluetooth Address: %02x:%02x:%02x:%02x:%02x:%02x\n",p_bd_addr[5],p_bd_addr[4],p_bd_addr[3],p_bd_addr[2],p_bd_addr[1],p_bd_addr[0]);
   }

  /**
   * Write Identity root key used to derive IRK and DHK(Legacy)
   */
  ret = aci_hal_write_config_data(CONFIG_DATA_IR_OFFSET, CONFIG_DATA_IR_LEN, (uint8_t*)a_BLE_CfgIrValue);
  if (ret != BLE_STATUS_SUCCESS)
  {
    APP_DBG_MSG("  Fail   : aci_hal_write_config_data command - CONFIG_DATA_IR_OFFSET, result: 0x%x \n", ret);
  }
  else
  {
    APP_DBG_MSG("  Success: aci_hal_write_config_data command - CONFIG_DATA_IR_OFFSET\n");
  }

  /**
   * Write Encryption root key used to derive LTK and CSRK
   */
  ret = aci_hal_write_config_data(CONFIG_DATA_ER_OFFSET, CONFIG_DATA_ER_LEN, (uint8_t*)a_BLE_CfgErValue);
  if (ret != BLE_STATUS_SUCCESS)
  {
    APP_DBG_MSG("  Fail   : aci_hal_write_config_data command - CONFIG_DATA_ER_OFFSET, result: 0x%x \n", ret);
  }
  else
  {
    APP_DBG_MSG("  Success: aci_hal_write_config_data command - CONFIG_DATA_ER_OFFSET\n");
  }

  /**
   * Set TX Power.
   */
  ret = aci_hal_set_tx_power_level(1, CFG_TX_POWER);
  if (ret != BLE_STATUS_SUCCESS)
  {
    APP_DBG_MSG("  Fail   : aci_hal_set_tx_power_level command, result: 0x%x \n", ret);
  }
  else
  {
    APP_DBG_MSG("  Success: aci_hal_set_tx_power_level command\n");
  }

  /**
   * Initialize GATT interface
   */
  ret = aci_gatt_init();
  if (ret != BLE_STATUS_SUCCESS)
  {
    APP_DBG_MSG("  Fail   : aci_gatt_init command, result: 0x%x \n", ret);
  }
  else
  {
    APP_DBG_MSG("  Success: aci_gatt_init command\n");
  }

  /**
   * Initialize GAP interface
   */
  role = 0;

#if (BLE_CFG_PERIPHERAL == 1)
  role |= GAP_PERIPHERAL_ROLE;
#endif /* BLE_CFG_PERIPHERAL == 1 */

#if (BLE_CFG_CENTRAL == 1)
  role |= GAP_CENTRAL_ROLE;
#endif /* BLE_CFG_CENTRAL == 1 */

/* USER CODE BEGIN Role_Mngt*/

/* USER CODE END Role_Mngt */

  if (role > 0)
  {
    const char *name = "P2PCLI";

    ret = aci_gap_init(role,
                       CFG_PRIVACY,
                       APPBLE_GAP_DEVICE_NAME_LENGTH,
                       &gap_service_handle,
                       &gap_dev_name_char_handle,
                       &gap_appearance_char_handle);

    if (ret != BLE_STATUS_SUCCESS)
    {
      APP_DBG_MSG("  Fail   : aci_gap_init command, result: 0x%x \n", ret);
    }
    else
    {
      APP_DBG_MSG("  Success: aci_gap_init command\n");
    }

    ret = aci_gatt_update_char_value(gap_service_handle, gap_dev_name_char_handle, 0, strlen(name), (uint8_t *) name);
    if (ret != BLE_STATUS_SUCCESS)
    {
      BLE_DBG_SVCCTL_MSG("  Fail   : aci_gatt_update_char_value - Device Name\n");
    }
    else
    {
      BLE_DBG_SVCCTL_MSG("  Success: aci_gatt_update_char_value - Device Name\n");
    }
  }

  ret = aci_gatt_update_char_value(gap_service_handle,
                                   gap_appearance_char_handle,
                                   0,
                                   2,
                                   (uint8_t *)&a_appearance);
  if (ret != BLE_STATUS_SUCCESS)
  {
    BLE_DBG_SVCCTL_MSG("  Fail   : aci_gatt_update_char_value - Appearance\n");
  }
  else
  {
    BLE_DBG_SVCCTL_MSG("  Success: aci_gatt_update_char_value - Appearance\n");
  }

  /**
   * Initialize IO capability
   */
  BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.ioCapability = CFG_IO_CAPABILITY;
  ret = aci_gap_set_io_capability(BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.ioCapability);
  if (ret != BLE_STATUS_SUCCESS)
  {
    APP_DBG_MSG("  Fail   : aci_gap_set_io_capability command, result: 0x%x \n", ret);
  }
  else
  {
    APP_DBG_MSG("  Success: aci_gap_set_io_capability command\n");
  }

  /**
   * Initialize authentication
   */
  BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.mitm_mode = CFG_MITM_PROTECTION;
  BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.encryptionKeySizeMin = CFG_ENCRYPTION_KEY_SIZE_MIN;
  BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.encryptionKeySizeMax = CFG_ENCRYPTION_KEY_SIZE_MAX;
  BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.Use_Fixed_Pin = CFG_USED_FIXED_PIN;
  BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.Fixed_Pin = CFG_FIXED_PIN;
  BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.bonding_mode = CFG_BONDING_MODE;

  ret = aci_gap_set_authentication_requirement(BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.bonding_mode,
                                               BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.mitm_mode,
                                               CFG_SC_SUPPORT,
                                               CFG_KEYPRESS_NOTIFICATION_SUPPORT,
                                               BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.encryptionKeySizeMin,
                                               BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.encryptionKeySizeMax,
                                               BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.Use_Fixed_Pin,
                                               BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.Fixed_Pin,
                                               CFG_IDENTITY_ADDRESS);
  if (ret != BLE_STATUS_SUCCESS)
  {
    APP_DBG_MSG("  Fail   : aci_gap_set_authentication_requirement command, result: 0x%x \n", ret);
  }
  else
  {
    APP_DBG_MSG("  Success: aci_gap_set_authentication_requirement command\n");
  }

  /**
   * Initialize whitelist
   */
  if (BleApplicationContext.BleApplicationContext_legacy.bleSecurityParam.bonding_mode)
  {
    ret = aci_gap_configure_whitelist();
    if (ret != BLE_STATUS_SUCCESS)
    {
      APP_DBG_MSG("  Fail   : aci_gap_configure_whitelist command, result: 0x%x \n", ret);
    }
    else
    {
      APP_DBG_MSG("  Success: aci_gap_configure_whitelist command\n");
    }
  }
  APP_DBG_MSG("==>> End Ble_Hci_Gap_Gatt_Init function\n\r");
}

static void Scan_Request(void)
{
  /* USER CODE BEGIN Scan_Request_1 */

  /* USER CODE END Scan_Request_1 */
  tBleStatus result;
  if (BleApplicationContext.Device_Connection_Status != APP_BLE_CONNECTED_CLIENT)
  {
    /* USER CODE BEGIN APP_BLE_CONNECTED_CLIENT */

    /* USER CODE END APP_BLE_CONNECTED_CLIENT */
    result = aci_gap_start_general_discovery_proc(SCAN_P, SCAN_L, CFG_BLE_ADDRESS_TYPE, 1);
    if (result == BLE_STATUS_SUCCESS)
    {
    /* USER CODE BEGIN BLE_SCAN_SUCCESS */

    /* USER CODE END BLE_SCAN_SUCCESS */
      APP_DBG_MSG(" \r\n\r** START GENERAL DISCOVERY (SCAN) **  \r\n\r");
    }
    else
    {
    /* USER CODE BEGIN BLE_SCAN_FAILED */

    /* USER CODE END BLE_SCAN_FAILED */
      APP_DBG_MSG("-- BLE_App_Start_Limited_Disc_Req, Failed \r\n\r");
    }
  }
  /* USER CODE BEGIN Scan_Request_2 */

  /* USER CODE END Scan_Request_2 */
  return;
}

static void Connect_Request(void)
{
  /* USER CODE BEGIN Connect_Request_1 */

  /* USER CODE END Connect_Request_1 */
  tBleStatus result;

  APP_DBG_MSG("\r\n\r** CREATE CONNECTION TO SERVER **  \r\n\r");

  if (BleApplicationContext.Device_Connection_Status != APP_BLE_CONNECTED_CLIENT)
  {
    result = aci_gap_create_connection(SCAN_P,
                                       SCAN_L,
                                       SERVER_REMOTE_ADDR_TYPE, SERVER_REMOTE_BDADDR,
                                       CFG_BLE_ADDRESS_TYPE,
                                       CONN_P1,
                                       CONN_P2,
                                       0,
                                       SUPERV_TIMEOUT,
                                       CONN_L1,
                                       CONN_L2);

    if (result == BLE_STATUS_SUCCESS)
    {
      /* USER CODE BEGIN BLE_CONNECT_SUCCESS */

      /* USER CODE END BLE_CONNECT_SUCCESS */
      BleApplicationContext.Device_Connection_Status = APP_BLE_LP_CONNECTING;

    }
    else
    {
      /* USER CODE BEGIN BLE_CONNECT_FAILED */

      /* USER CODE END BLE_CONNECT_FAILED */
      BleApplicationContext.Device_Connection_Status = APP_BLE_IDLE;

    }
  }
  /* USER CODE BEGIN Connect_Request_2 */

  /* USER CODE END Connect_Request_2 */
  return;
}

static void Switch_OFF_GPIO()
{
  /* USER CODE BEGIN Switch_OFF_GPIO */

  /* USER CODE END Switch_OFF_GPIO */
}

const uint8_t* BleGetBdAddress(void)
{
  uint8_t *p_otp_addr;
  const uint8_t *p_bd_addr;
  uint32_t udn;
  uint32_t company_id;
  uint32_t device_id;

  udn = LL_FLASH_GetUDN();

  if (udn != 0xFFFFFFFF)
  {
    company_id = LL_FLASH_GetSTCompanyID();
    device_id = LL_FLASH_GetDeviceID();

    /**
     * Public Address with the ST company ID
     * bit[47:24] : 24bits (OUI) equal to the company ID
     * bit[23:16] : Device ID.
     * bit[15:0] : The last 16bits from the UDN
     * Note: In order to use the Public Address in a final product, a dedicated
     * 24bits company ID (OUI) shall be bought.
     */
    a_BdAddrUdn[0] = (uint8_t)(udn & 0x000000FF);
    a_BdAddrUdn[1] = (uint8_t)((udn & 0x0000FF00) >> 8);
    a_BdAddrUdn[2] = (uint8_t)device_id;
    a_BdAddrUdn[3] = (uint8_t)(company_id & 0x000000FF);
    a_BdAddrUdn[4] = (uint8_t)((company_id & 0x0000FF00) >> 8);
    a_BdAddrUdn[5] = (uint8_t)((company_id & 0x00FF0000) >> 16);

    p_bd_addr = (const uint8_t *)a_BdAddrUdn;
  }
  else
  {
    p_otp_addr = OTP_Read(0);
    if (p_otp_addr)
    {
      p_bd_addr = ((OTP_ID0_t*)p_otp_addr)->bd_address;
    }
    else
    {
      p_bd_addr = a_MBdAddr;
    }
  }

  return p_bd_addr;
}

/* USER CODE BEGIN FD_LOCAL_FUNCTIONS */

/* USER CODE END FD_LOCAL_FUNCTIONS */

/*************************************************************
 *
 * WRAP FUNCTIONS
 *
 *************************************************************/
void hci_notify_asynch_evt(void* pdata)
{
  UTIL_SEQ_SetTask(1 << CFG_TASK_HCI_ASYNCH_EVT_ID, CFG_SCH_PRIO_0);
  return;
}

void hci_cmd_resp_release(uint32_t flag)
{
  UTIL_SEQ_SetEvt(1 << CFG_IDLEEVT_HCI_CMD_EVT_RSP_ID);
  return;
}

void hci_cmd_resp_wait(uint32_t timeout)
{
  UTIL_SEQ_WaitEvt(1 << CFG_IDLEEVT_HCI_CMD_EVT_RSP_ID);
  return;
}

static void BLE_UserEvtRx(void * pPayload)
{
  SVCCTL_UserEvtFlowStatus_t svctl_return_status;
  tHCI_UserEvtRxParam *pParam;

  pParam = (tHCI_UserEvtRxParam *)pPayload;

  svctl_return_status = SVCCTL_UserEvtRx((void *)&(pParam->pckt->evtserial));
  if (svctl_return_status != SVCCTL_UserEvtFlowDisable)
  {
    pParam->status = HCI_TL_UserEventFlow_Enable;
  }
  else
  {
    pParam->status = HCI_TL_UserEventFlow_Disable;
  }

  return;
}

static void BLE_StatusNot(HCI_TL_CmdStatus_t status)
{
  uint32_t task_id_list;
  switch (status)
  {
    case HCI_TL_CmdBusy:
      /**
       * All tasks that may send an aci/hci commands shall be listed here
       * This is to prevent a new command is sent while one is already pending
       */
      task_id_list = (1 << CFG_LAST_TASK_ID_WITH_HCICMD) - 1;
      UTIL_SEQ_PauseTask(task_id_list);
      break;

    case HCI_TL_CmdAvailable:
      /**
       * All tasks that may send an aci/hci commands shall be listed here
       * This is to prevent a new command is sent while one is already pending
       */
      task_id_list = (1 << CFG_LAST_TASK_ID_WITH_HCICMD) - 1;
      UTIL_SEQ_ResumeTask(task_id_list);
      break;

    default:
      break;
  }
  return;
}

void SVCCTL_ResumeUserEventFlow(void)
{
  hci_resume_flow();
  return;
}

/* USER CODE BEGIN FD_WRAP_FUNCTIONS */
/* USER CODE BEGIN FD */

static uint8_t crc8_compute(const uint8_t *pdata, uint16_t data_size, uint8_t crc_in)
{
    uint8_t cnt, data_tmp;
    const uint8_t crc_poly = 0x07;

    while (data_size--) {
        data_tmp = *(pdata++);
        crc_in ^= data_tmp;
        for (cnt = 0; cnt < 8; cnt++) {
            crc_in = (crc_in & 0x80) ? (crc_in << 1) ^ crc_poly : (crc_in << 1);
        }
    }
    return crc_in;
}

static uint16_t O2Ring_BuildCommand(uint8_t cmd, uint8_t *out_buf)
{
    out_buf[0] = 0xA5;
    out_buf[1] = cmd;
    out_buf[2] = cmd ^ 0xFF;
    out_buf[3] = 0x00;              // Pkg.Type = Request
    out_buf[4] = o2ring_pkg_no++;
    out_buf[5] = 0x00;              // Length low
    out_buf[6] = 0x00;              // Length high
    out_buf[7] = crc8_compute(out_buf, 7, 0x00);

    if (o2ring_pkg_no == 0xFF) o2ring_pkg_no = 0x00;
    return 8;
}

static void O2Ring_RequestRealtimeData(void)
{
    uint8_t cmd_buf[8];
    uint16_t len = O2Ring_BuildCommand(0x04, cmd_buf);

    tBleStatus status = aci_gatt_write_without_resp(
        BleApplicationContext.BleApplicationContext_legacy.connectionHandle,
        O2RING_WRITE_HANDLE,
        len,
        cmd_buf
    );

    if (status != BLE_STATUS_SUCCESS)
        {
            printf(">> ERROR TX GATT: 0x%02X", status);
        }
}



static void O2RingS_ParsePacket(const uint8_t *buf, uint16_t total_len)
{
    if (buf[0] != 0xA5 || buf[1] != 0x04) return;

    uint16_t data_len = buf[5] | (buf[6] << 8);
    if ((uint16_t)(7 + data_len + 1) > total_len) return; // paquete incompleto

    const uint8_t *d = &buf[7];

    /* --- Campos ya confirmados funcionando --- */
      GlobalORing_t.GlobalRecordTime     = d[0] | (d[1]<<8) | (d[2]<<16) | (d[3]<<24);
      GlobalORing_t.GlobalRunStatus      = d[4];
      GlobalORing_t.GlobalSensorState    = d[5];
      GlobalORing_t.GlobalSpo2           = d[6];
      GlobalORing_t.GlobalPiX10          = d[7];
      GlobalORing_t.GlobalPr             = d[8] | (d[9] << 8);
      GlobalORing_t.GlobalFlag           = d[10];
      GlobalORing_t.GlobalMotion         = d[11];
      GlobalORing_t.GlobalBatteryState   = d[12];
      GlobalORing_t.GlobalBatteryPercent = d[13];

    /* --- Forma de onda PPG --- */
//    uint16_t sampling_num_field = d[24] | (d[25] << 8); // valor declarado en el protocolo
//    uint16_t waveform_len = (data_len > O2RING_HEADER_TOTAL_LEN)
//                             ? (data_len - O2RING_HEADER_TOTAL_LEN)
//                             : 0;

//    if (sampling_num_field != waveform_len) {
//        printf("[O2Ring] AVISO: sampling_num declarado=%u vs calculado=%u\r\n",
//               sampling_num_field, waveform_len);
//    }

//     const uint8_t *waveform = &d[O2RING_HEADER_TOTAL_LEN];
//     GlobalWaveform = waveform;
//     Globalspo2 = spo2;
//      Globalpr = pr;

//    printf("[O2Ring] t=%lus SpO2=%u%% PI=%u.%u%% PR=%u bpm Se=%u Bp=%u  | wave_len=%u\r\n",
//           (unsigned long)GlobalORing_t.GlobalRecordTime, GlobalORing_t.GlobalSpo2, GlobalORing_t.GlobalPiX10/10, GlobalORing_t.GlobalPiX10%10, GlobalORing_t.GlobalPr,
//		   GlobalORing_t.GlobalSensorState,GlobalORing_t.GlobalBatteryPercent, waveform_len);

    /* === Envío de la forma de onda hacia la PC para graficar === */
//    O2Ring_SendWaveformToUART(waveform, waveform_len);
    /* === Preparar la forma de onda para la nube === */
        //O2Ring_ProcessWaveformForCloud(waveform, waveform_len);
}


//static void O2Ring_SendWaveformToUART(const uint8_t *waveform, uint16_t len)
//{
//    char line[16];
//    for (uint16_t i = 0; i < len; i++) {
//        int n = snprintf(line, sizeof(line), "WAVE:%u\n", waveform[i]);
//        GlobalWaveform = (uint8_t*)line;
////   HAL_UART_Transmit(&hlpuart1, (uint8_t*)line, n, HAL_MAX_DELAY);
//        // Ajusta 'huart1' al handle real de tu UART configurado en CubeMX
//    }
//}



//static void O2Ring_ProcessWaveformForCloud(const uint8_t *waveform, uint16_t len)
//{
//    uint16_t offset = 0;
//    GlobalWaveformStr[0] = '\0';
//
//    // Guarda el último valor válido entre llamadas (inicia en 100 por defecto)
//    static uint8_t last_valid_sample = 100;
//
//    for (uint16_t i = 0; i < len; i++) {
//        if (offset >= sizeof(GlobalWaveformStr) - 10) break;
//
//        // === FILTRO DE MARCADOR 0x9C ===
//        uint8_t sample_to_write = waveform[i];
//
//        if (sample_to_write == 0x9C) {
//            sample_to_write = last_valid_sample; // Sustituye el marcador por la muestra previa
//        } else {
//            last_valid_sample = sample_to_write; // Actualiza el valor válido
//        }
//
//        int written = snprintf(GlobalWaveformStr + offset,
//                               sizeof(GlobalWaveformStr) - offset,
//                               "%u,",
//                               sample_to_write);
//        offset += written;
//    }
//
//    // === LIMPIEZA GARANTIZADA DE LA COMA FINAL ===
//    if (offset > 0 && GlobalWaveformStr[offset - 1] == ',') {
//        GlobalWaveformStr[offset - 1] = '\0';
//    }
//}

static void O2RingS_HandleNotifyChunk(const uint8_t *data, uint16_t len)
{
    if (o2ring_rx_len == 0 && data[0] != 0xA5) return;
    if (o2ring_rx_len + len > O2RING_RX_BUF_SIZE) { o2ring_rx_len = 0; return; }

    memcpy(&o2ring_rx_buf[o2ring_rx_len], data, len);
    o2ring_rx_len += len;

    if (o2ring_rx_len < 7) return; // aún no llega el header completo

    uint16_t data_len = o2ring_rx_buf[5] | (o2ring_rx_buf[6] << 8);
    uint16_t total_expected = 7 + data_len + 1; // header + data + CRC

    if (o2ring_rx_len < total_expected) return; // sigue incompleto

    O2RingS_ParsePacket(o2ring_rx_buf, o2ring_rx_len);
    o2ring_rx_len = 0; // listo para el siguiente paquete
}

static void Task_StartBleConn(void)
{
    tBleStatus conn_status = aci_gap_create_connection(
        0x00A0, 0x0050,
        Target_BdAddr_Type,
        Target_BdAddr,
        0x00,
        0x000C, 0x000C,
        0, 0x00C8,
        0x0000, 0x0000
    );

    if (conn_status != BLE_STATUS_SUCCESS) {
        printf("Error al solicitar conexion: 0x%02X\r\n", conn_status);
        BleApplicationContext.Device_Connection_Status = APP_BLE_IDLE;
    } else {
        printf("Solicitud de conexion enviada con exito.\r\n");
    }
}
/************************************************/
/*
 * @brief Funciones HW_TS y UTIL_SEQ para Bluetooth.
 */

void O2Ring_Poll(void)
{
        O2Ring_RequestRealtimeData();
        last_cmd_tick = HAL_GetTick();
}

static void Timer_O2Ring_Poll_Callback(void)
{
  /* Marca la tarea para que el secuenciador la ejecute en el contexto main (Thread) */
  UTIL_SEQ_SetTask(1 << CFG_TASK_O2RING_POLL_ID, CFG_SCH_PRIO_3);
}

/* Función pública para inicializar el timer de polling */
void APP_BLE_O2Ring_Timer_Init(void)
{
    HW_TS_Create(CFG_TIM_PROC_ID_ISR, &Timer_O2Ring_Poll_Id, hw_ts_Repeated, Timer_O2Ring_Poll_Callback);
    HW_TS_Start(Timer_O2Ring_Poll_Id, (1000000 / CFG_TS_TICK_VAL)); // 1000 ms
}

/*******************************************************/
/*
 * @brief Funciones HW_TS y UTIL_SEQ para SPI.
 */

void Task_ReadAccelerometer(void)
{
    // Ejecuta la función optimizada de lectura SPI
    Posicion = CalculaPosicion(&hspi2, GPIOC, SPI2_CS_Pin);
}

static void Timer_Acc_Callback(void)
{
    UTIL_SEQ_SetTask(1 << CFG_TASK_ACCELEROMETER_ID, CFG_SCH_PRIO_2);
}

void APP_BLE_Acel_TImer_Init(void)
{
	 HW_TS_Create(CFG_TIM_PROC_ID_ISR, &Timer_Acc_Id, hw_ts_Repeated, Timer_Acc_Callback);
	 HW_TS_Start(Timer_Acc_Id, (100000 / CFG_TS_TICK_VAL));		//100ms
}
/*******************************************************************/
/*
 * @brief Funciones HW_TS y UTIL_SEQ para ADC de canales inyestados.
 */

void APP_BLE_ReadAnalog(void)
{
//	 HAL_ADC_Start_DMA(&hadc1, adc_buff, 2);
	// El bucle principal se encarga de disparar los canales inyectados de forma segura
	HAL_ADCEx_InjectedStart_IT(&hadc1);
}

static void  Timer_Analog_Callback(void)
{
	UTIL_SEQ_SetTask(1<<CFG_TASK_PECHO_ID, CFG_SCH_PRIO_1);
}


void APP_BLE_AnalogTimer(void)
{
	HW_TS_Create(CFG_TIM_PROC_ID_ISR, &Timer_Analog_Id, hw_ts_Repeated, Timer_Analog_Callback);
	HW_TS_Start(Timer_Analog_Id, (16000 / CFG_TS_TICK_VAL));
}

//********************************************************************
/*
 * @brief Función ejecutada por UTIL_SEQ para ADC de canal regular.
 * 		  La frecuencia depende de Timer 2.
 */
void Audio_Process_Task(void) {
	/* Aqui se ejecuta de manera segura la libería de procesamineto de audio / ronquido */
	Microphone_Module(&mic1_PSG);
}

/* USER CODE END FD */
/* USER CODE END FD_WRAP_FUNCTIONS */
