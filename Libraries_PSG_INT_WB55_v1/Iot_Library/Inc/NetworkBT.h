/*
 * NetworkBT.h
 *
 *  Created on: Mar 11, 2026
 *      Author: USER
 */

#ifndef NETWORKBT_H_
#define NETWORKBT_H_

#include  "stdbool.h"
#include "main.h"
#include <stdint.h>




typedef enum
    {
	 BLUETOOTH_COMMAND_MODE,
	 BLUETOOTH_PERIPHERAL_MODE

    }MODE_BLUETOOTH;

void Mode_BT(MODE_BLUETOOTH MODE);
void SetModeBT (bool State);
void ConnectBT(void);
void GettingDataBT();



#endif /* NETWORKBT_H_ */

