/*
 * RealTime.h
 *
 *  Created on: Mar 12, 2026
 *      Author: USER
 */

#ifndef REALTIME_H_
#define REALTIME_H_


#include "stdint.h"
#include "main.h"
#include "ExpressLink.h"
#include "stdbool.h"
#include "stdio.h"
#include "string.h"
#include <stdlib.h>


#define PRECISION_UTC_MILLISECOND	    1

bool APP_Time_Request_Parse_Task(void);

uint32_t TIME_Utility_Gregorian_To_Epoch(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second);
int  TimeStamp (int64_t TimeData);
int TimeStamp_Externo(uint32_t tick_externo, uint32_t tick_local_arribo);
//uint64_t TimeStamp_Externo(uint32_t tick_externo, uint32_t tick_local_arribo);
uint64_t TimeStampNum(int64_t TimeData);

#endif /* REALTIME_H_ */
