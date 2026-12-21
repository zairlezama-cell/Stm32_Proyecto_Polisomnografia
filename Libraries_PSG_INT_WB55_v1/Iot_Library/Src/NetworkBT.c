/*
 * NetworkBT.C
 *
 *  Created on: Mar 9, 2026
 *      Author: USER
 */

#include "NetworkBT.h"

#include <stdio.h>
#include <stdlib.h>


extern char msgBuffer5[50];
extern int flagPresure;
float Flujo_BT [10] = {0.0};
float Presion_BT = 0.0;
extern int DataArrived;
extern int index5;
int flagStreamBT = 0;

int Global_Index = 0;

uint8_t CMD_SCAN_START[] = {0x02, 0x09, 0x00, 0x00, 0x0B};
uint8_t CMD_SCAN_STOP[] = {0x02, 0x0A, 0x00, 0x00, 0x08};
uint8_t CMD_GET_DEVICES[] = {0x02, 0x0B, 0x00, 0x00, 0x09};
uint8_t CMD_CONNECT_REQ[] = {0x02, 0x06, 0x06, 0x00, 0x48, 0x83, 0x21, 0xDA, 0x18, 0x00, 0x2A};
uint8_t CMD_PASSKEY_REQ[] = {0x02, 0x0D, 0x06, 0x00, 0x31, 0x32, 0x33, 0x31, 0x32, 0x33, 0x09};
uint8_t CMD_SEC_FLAG[] = {0x02, 0x11, 0x02, 0x00, 0x0C, 0x03, 0x1E};

extern UART_HandleTypeDef huart5;


void Mode_BT(MODE_BLUETOOTH MODE)
{
	switch(MODE)
	{
	case BLUETOOTH_COMMAND_MODE:

		SetModeBT(false);
		ConnectBT();
		printf("COMMAND MODE READY");
		break;

	case BLUETOOTH_PERIPHERAL_MODE:

		SetModeBT(true);
		printf("PERIPHERAL MODE READY");
		break;

	default :
		break;
	}

}


void SetModeBT (bool State)
{
//	HAL_GPIO_WritePin(OP_MODE_BT_GPIO_Port, OP_MODE_BT_Pin, State);   // Pheriperal Mode HIGH / Command mode: LOW
//	HAL_GPIO_WritePin(RST_BT_GPIO_Port, RST_BT_Pin, 0);
//    HAL_Delay(100);
//	HAL_GPIO_WritePin(RST_BT_GPIO_Port, RST_BT_Pin, 1);
	printf("MODE COMMAND READY \r\n");
}

void ConnectBT(void)
{
//	HAL_Delay(5000);
//	printf("CMD_SEC_FLAG \r\n");
//	HAL_UART_Transmit(&huart5, CMD_SEC_FLAG, sizeof(CMD_SEC_FLAG), HAL_MAX_DELAY);
//	HAL_Delay(5000);
//	printf("CMD_SCAN_START \r\n");
//	HAL_UART_Transmit(&huart5, CMD_SCAN_START, sizeof(CMD_SCAN_START), HAL_MAX_DELAY);
//	HAL_Delay(9000);
//	printf("CMD_SCAN_STOP \r\n");
//	HAL_UART_Transmit(&huart5, CMD_SCAN_STOP, sizeof(CMD_SCAN_STOP), HAL_MAX_DELAY);
//	 HAL_Delay(5000);
//	 printf("CMD_CONNECT_REQ \r\n");
//	HAL_UART_Transmit(&huart5, CMD_CONNECT_REQ, sizeof(CMD_CONNECT_REQ), HAL_MAX_DELAY);
//	HAL_Delay(5000);
//	printf("CMD_PASSKEY_REQ \r\n");
//	HAL_UART_Transmit(&huart5, CMD_PASSKEY_REQ, sizeof(CMD_PASSKEY_REQ), HAL_MAX_DELAY);
}


void GettingDataBT()
{

//
////	if (msgBuffer5[0] == 'F' && flagPresure == 1 )
////	{
////	    sscanf(msgBuffer5, "F%f", &Presion_BT);
////	    printf("Presion: %.2f PSI\r\n", Presion_BT);
////	    flagPresure = 0;
////
////	 }
////	 else if (msgBuffer5[0] == 'P')
////	 {
////	   sscanf(msgBuffer5, "P%f", &Flujo_BT[Global_Index++]);
////
////	   if(Global_Index == 10 )
////	     {
////	       printf("Flujo: \r\n");
////	       for(int i = 0; i <10; i++ )
////	         {
////	           printf("%.2f L/min\r\n", Flujo_BT[i]);
////	          }
//
//	   Global_Index = 0;
//	  flagPresure = 1;
//	  flagStreamBT = 1;
//
//	     }
//	 }
	DataArrived = 0;
	   index5 = 0;



 }



