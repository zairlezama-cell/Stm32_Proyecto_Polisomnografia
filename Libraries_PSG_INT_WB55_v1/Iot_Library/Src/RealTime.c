/*
 * RealTime.c
 *
 *  Created on: Mar 12, 2026
 *      Author: USER
 */



#include "RealTime.h"


volatile uint64_t g_T_UTC_Base = 0;
volatile uint32_t g_T_SysTick_Base = 0;

extern char json_buffer[128];
 uint8_t ContadorTicks;
extern int len;
uint64_t First_Epoch_Base = 0;

extern char *buffer;
extern uint16_t buffer_size;

static const uint8_t days_in_month[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

static bool is_leap(uint16_t year) {
    // Un año es bisiesto si es divisible por 4, excepto si es divisible por 100
    // pero no por 400.
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}


uint32_t TIME_Utility_Gregorian_To_Epoch(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second)
{
    uint32_t days = 0;


    if (year < 1970 || month == 0 || month > 12 || day == 0 || day > 31 || hour > 23 || minute > 59 || second > 59)   // Validación mínima: La hora debe ser después del Epoch (1970) y los valores deben ser razonables.
    {
        return 0;
    }


    for (uint16_t y = 1970; y < year; y++)     // 1. Días por Años: Contar días desde 1970 hasta el año actual (exclusivo).
    {
        days += is_leap(y) ? 366 : 365;
    }


    for (uint8_t m = 1; m < month; m++)         // 2. Días por Meses: Contar días desde Enero hasta el mes actual (exclusivo).
    {
        days += days_in_month[m];

        if (m == 2 && is_leap(year))           // Añadir el día extra si es bisiesto y estamos después de febrero (m=2)
        {
            days += 1;
        }
    }

    days += day - 1;
    uint32_t seconds_of_day = (uint32_t)(hour * 3600UL) + (uint32_t)(minute * 60UL) + (uint32_t)second;     // 4. Conversión a Segundos: (Días totales * 86400) + Segundos transcurridos del día
    // 86400UL es el número de segundos en un día (24 * 60 * 60).
    uint32_t total_seconds = (days * 86400UL) + seconds_of_day;

    return total_seconds;
}

bool APP_Time_Request_Parse_Task(void)
{
    char *response;
    uint64_t current_utc_time = 0; // Almacenará el resultado del parsing.

    // Si la hora ya es válida, salimos inmediatamente (Guardia de re-sincronización)
    if (g_T_UTC_Base > 0) return true;

    // -----------------------------------------------------------------
    // PASO 1: Solicitud de Hora (AT+TIME? - BLOQUEANTE)
    // -----------------------------------------------------------------
    // Esta llamada re-envía el comando continuamente si la respuesta no es inmediata,
    // pero garantiza el llenado de 'response'.
//HAL_Delay(20000);
    response = ExpressLink_GetTime();
    //response = ExpressLink_GetTime_DMA();
#if EXPRESSLINK_DEBUG
    printf("Tiempo: %s\r\n", response); //OK date 2026/01/12 time 22:44:34.77 SNTP
#endif
    // 2. Control de Puntero (Validar respuesta)
    if (response == NULL || *response == '\0') return false;

    // -----------------------------------------------------------------
    // PASO 2: Parseo de la Respuesta con Truncamiento
    // -----------------------------------------------------------------
    if (strstr(response, "OK date") != NULL)
    {
        int l_year = 0, l_month = 0, l_day = 0, l_hour = 0, l_minute = 0, l_second = 0, l_millisec = 0;

        char *date_start = strstr(response, "date ");


        if (date_start != NULL)
        {
            date_start += 5; // Saltar "date "


#if EXPRESSLINK_DEBUG
			printf("Data: %s\r\n", date_start);
#endif
            char ms_str[5] = "00000";
			// CRÍTICO: El formato sscanf ahora es SIMPLE y exacto (sin %f, sin %*s).
            uint8_t parseo = sscanf(date_start, "%d/%d/%d time %d:%d:%d.%[0-9] SNTP", &l_year, &l_month, &l_day, &l_hour, &l_minute, &l_second, ms_str);

            if (parseo >= 3) { // Si al menos leyó año, mes y día
                // Si el módulo es el que cuenta desde 0 (Módulo 2),
                // marzo llega como 2. Al sumarle 1, entrará a la función como 3.
                // El Módulo 1 (que ya da 3) marcaría 4, lo cual sería un problema.

                // OPCIÓN A (Manual): Si sabes que ESTE código es solo para el Módulo 2:
//            	+ 1
                l_month = l_month ;
            }


#if EXPRESSLINK_DEBUG
            printf("Parseo de data: %u DATA: %s\r\n", parseo, date_start);
            printf("year: %u month: %u day: %u hour: %u minute: %u second: %u millisecond: %u\r\n",
                  l_year,  l_month,  l_day,  l_hour,  l_minute,  l_second,  l_millisec);
#endif
            if (parseo == 7)
            {
                // Conversión a Epoch (Usando la librería externa time_utility)
                uint32_t current_utc_second = TIME_Utility_Gregorian_To_Epoch((uint16_t)l_year, (uint8_t)l_month, (uint8_t)l_day, (uint8_t)l_hour, (uint8_t)l_minute, (uint8_t)l_second);
#if PRECISION_UTC_MILLISECOND
                uint8_t len = strlen(ms_str);
                l_millisec = atoi(ms_str);
                if (len == 2) l_millisec = l_millisec * 10;
                else if (len == 1) l_millisec = l_millisec * 100;
                uint64_t current_utc_millisec = ((uint64_t)current_utc_second * 1000) + ((uint32_t)l_millisec);// * 10);
                current_utc_time = current_utc_millisec;
#else
                current_utc_time = current_utc_second;
#endif
            }
        }
    }

    // -----------------------------------------------------------------
    // PASO 3: Validación y Almacenamiento
    // -----------------------------------------------------------------
    // Verificar que sea una hora válida (mayor a 1 Ene 2024 - 1704067200UL)
    //current_utc_time_s = 1764952937;
#if PRECISION_UTC_MILLISECOND
#if EXPRESSLINK_DEBUG
    // Forma manual de imprimir uint64_t sin usar %llu
    uint32_t high = (uint32_t)(current_utc_time / 1000); // Segundos
    uint32_t low = (uint32_t)(current_utc_time % 1000);  // Milisegundos residuo
    printf("Tiempo EPOCH: %lu%03lu\r\n", high, low);
#endif
    if (current_utc_time > 1704067200000ULL)
#else
#if EXPRESSLINK_DEBUG
    printf("Tiempo EPOCH: %llu\r\n", current_utc_time);
#endif
    if (current_utc_time > 1704067200UL)
#endif
    {
        // **ACTUALIZACIÓN DE ESTADO GLOBAL:** Si el parsing es exitoso, actualizamos.
        g_T_UTC_Base = current_utc_time; // milisegundos tiempo de AWS
        g_T_SysTick_Base = HAL_GetTick(); // Toma tim en milis

        // 🚨 Al retornar TRUE, el Scheduler avanza el estado y deja de llamar AT+TIME?.
        return true; // ¡Éxito!
    }

    return false; // El parsing falló o la hora era inválida, reintentar (lo cual re-ejecuta ExpressLink_GetTime()).
}


int  TimeStamp (int64_t TimeData)
{
//	char buffer[128];
	int bytes_written;

	 if (g_T_UTC_Base == 0 || g_T_SysTick_Base == 0) return 0;

	 int64_t delta_ticks_ms = TimeData - (int64_t)g_T_SysTick_Base;
	 uint64_t current_sample_epoch = (uint64_t)((int64_t)g_T_UTC_Base + delta_ticks_ms);

	 uint32_t current_sample_epoch_s  = (uint32_t)(current_sample_epoch / 1000);
	 uint32_t current_sample_epoch_ms = (uint32_t)(current_sample_epoch % 1000);

	 bytes_written = snprintf(json_buffer, sizeof(json_buffer), "{\"data\":[{\"t\":%lu%03lu", current_sample_epoch_s, current_sample_epoch_ms);

	 return bytes_written;
}


uint64_t TimeStampNum(int64_t TimeData)
{
    if (g_T_UTC_Base == 0 || g_T_SysTick_Base == 0) {
        return 0;
    }

    int64_t delta_ticks_ms = TimeData - (int64_t)g_T_SysTick_Base;
    int64_t epoch_ms = (int64_t)g_T_UTC_Base + delta_ticks_ms;

    if (epoch_ms < 0) {
        return 0;
    }

    return (uint64_t)epoch_ms;
}
