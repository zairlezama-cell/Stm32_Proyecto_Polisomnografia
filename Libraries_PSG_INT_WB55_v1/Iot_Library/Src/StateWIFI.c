/*
 * StateWIFI.c
 *
 *  Created on: Mar 9, 2026
 *      Author: Ing. Zair Yael Lezama Garcia
 */

#include "StateMachineWiFi.h"
#include "app_ble.h"
#include "audio_processing.h"
#include "RealTime.h"

#include "CofigAcel.h"

char topic_buffer[128];
char json_buffer[500];

char thing_name[40];

//extern char GlobalWaveformStr[512];
extern  uint8_t FlagDato;
uint32_t Valortimepo;
uint16_t bytesTimeSensor;
float  CanulaGlobal;
////////////// Variables Cola /////////////

static DatoNube_t cola_muestras[CAPACIDAD_COLA];
static uint8_t intentos = 0;
static int cola_frente = 0;
static int cola_final = 0;
static uint8_t cola_elementos = 0;


uint32_t Numero = 0 ;
uint32_t ValorActual = 0;
uint32_t ValAnteriorNumero = 0;


ExpressLink_state_t StateIOT;

bool StateSendMessage = false;


int64_t TimeSensorRead;
//int bytesTimeSensor;


int8_t Posicion;
extern float pitch;
extern float roll;
extern volatile float acc_adc1;
extern volatile float acc_adc2;
extern volatile float acc_adc3;
extern  SnoreMicrophone_t mic1_PSG;


bool ActiveIoT(){

	char  *MSJ;

MSJ = ExpressLink_Test();
    if(strstr(MSJ,"OK") != NULL)
    {
      return true;
    }

    else
    {
    	return  false;
    }
}


bool SetSSID(){

	char  *MSJ;

	MSJ = ExpressLink_SetSSID(EXPRESSLINK_WIFI_SSID);

	if(strstr(MSJ,"OK") != NULL)
	{

		return true;
	}

	else
	{
		return false;
	}
}

bool SetPassPhrase()
{
	char  *MSJ;

	MSJ = ExpressLink_SetPassphrase(EXPRESSLINK_WIFI_PASSWORD);

	if(strstr(MSJ,"OK") != NULL)
	{
		return true;
	}
	else{
		return false;
	}

}

bool SetEndPoint()
{
	char  *MSJ;
	MSJ = ExpressLink_SetEndpoint((char *)&EXPRESSLINK_AWS_IOT_ENDPOINT);

	if(strstr(MSJ,"OK") != NULL)
	{
	  return true;
	}
	  else
	{
	  return false;
	}
}


bool StateConnect()
{

	char  *MSJ;

	MSJ = ExpressLink_Connect();

	if(strstr(MSJ,"OK 1 CONNECTED") != NULL)
		{
			return true;
		}
		else{
			return false;
		}
}


bool SetTopic(uint8_t Index,const char *Status)
{
	char  *MSJ;

	sprintf(topic_buffer, "%s%s%s%s", TOPIC_SUFFIX_BUSINESS, TOPIC_SUFFIX_DEVICE, thing_name, Status);

	MSJ =  ExpressLink_SetTopic(Index, topic_buffer); //
	if(strstr(MSJ,"OK") != NULL)
		{
			return true;
		}
		else{
			return false;
			}
}


bool StartMessage()
{
		char  *MSJ;


	MSJ = ExpressLink_SendMessage(TOPIC_INDEX_STATUS, (char *)PING_PAYLOAD);
		if(strstr(MSJ,"OK") != NULL)
		   {
			return true;
			}
		else{
			return false;
			}
}

bool GetThingName(char *out, size_t out_size) {
    if (out == NULL || out_size == 0) {
        return false;
    }
    out[0] = '\0';

    char *response = ExpressLink_GetThingName();
    if (response == NULL || strlen(response) <= 2) {
        return false;
    }

    char temp[64]; // copia local para no mutar el buffer interno del SDK
    strncpy(temp, response, sizeof(temp) - 1);
    temp[sizeof(temp) - 1] = '\0';

    char *p = strpbrk(temp, "\r\n");
    if (p != NULL) {
        *p = '\0';
    }

    strncpy(out, temp, out_size - 1);
    out[out_size - 1] = '\0';
    return true;
}

void PreparingMessage(DatoNube_t *bloque) {
    TimeSensorRead = HAL_GetTick();
    uint16_t bytesTimeSensor = TimeStamp(TimeSensorRead);

    int32_t p1_d10     = (int32_t)(bloque->P1 * 10.0f);
    int32_t p2_d10     = (int32_t)(bloque->P2 * 10.0f);
    int32_t canula_d10 = (int32_t)(bloque->Canula * 10.0f);
    int32_t snore_d10  = (int32_t)(bloque->SnoreAudio * 10.0f);

    uint64_t ts = bloque->TimeStap;
    uint32_t ts_hi = (uint32_t)(ts >> 32);
    uint32_t ts_lo = (uint32_t)(ts & 0xFFFFFFFFULL);

    // Si en el backend/dashboard reconstruyes: valor = ts_hi * 4294967296 + ts_lo
    // O bien, para un número decimal directo sin %llu (válido hasta ~4.29e12 ms):
    uint32_t ts_miles_millones = (uint32_t)(ts / 1000000000ULL);
    uint32_t ts_resto          = (uint32_t)(ts % 1000000000ULL);

    int len = snprintf(
        json_buffer + bytesTimeSensor,
        sizeof(json_buffer) - bytesTimeSensor,
        ",\"O\":%u,\"R\":%u,\"B\":%u,\"S\":%u,\"M\":%d,\"pi\":%d,\"ro\":%d,"
        "\"P1\":%ld,\"P2\":%ld,\"CA\":%ld,\"E\":%ld,\"SN\":%ld,\"DR\":%ld,\"IS\":%ld,"
        "\"TS\":%lu%09lu,\"TS_HI\":%lu,\"TS_LO\":%lu}]}",
        (unsigned int)bloque->Spo2,
        (unsigned int)bloque->GlobalPr,
        (unsigned int)bloque->GlobalBatteryPercent,
        (unsigned int)bloque->GlobalSensorState,
        (int)bloque->Posicion,
        (int)bloque->pitch,
        (int)bloque->roll,
        (long)p1_d10,
        (long)p2_d10,
        (long)canula_d10,
        (long)snore_d10,
        (long)bloque->SnoreCounter,
        (long)bloque->DurationMs,
        (long)bloque->InterSnoreMs,
        (unsigned long)ts_miles_millones,
        (unsigned long)ts_resto,
        (unsigned long)ts_hi,
        (unsigned long)ts_lo
    );
    (void)len;
}


//void PreparingMessage (DatoNube_t *bloque){
//
//	memset(json_buffer, 0, sizeof(json_buffer)); // Limpia basura previa
//		 TimeSensorRead = HAL_GetTick();
//
//		 bytesTimeSensor = TimeStamp (TimeSensorRead);
//
//
//		uint8_t Cantidad =  snprintf(json_buffer + bytesTimeSensor,sizeof(json_buffer) - bytesTimeSensor,
//				 ",\"O\":[%u],\"R\":[%u],\"B\":[%u],\"S\":[%u],\"M\":[%d],\"pitch\":[%d],\"roll\":[%d],\"P1\":[%.1f],\"P2\":[%.1f],\"CA\":[%.1f],\"E\":[%.1f],\"SN\":[%ld],\"DR\":[%ld],\"IS\":[%ld]}]}",//,\"W\":[%s]
//		 bloque->Spo2,
//		 bloque->GlobalPr,
//		 bloque->GlobalBatteryPercent,
//		 bloque->GlobalSensorState,
//		 bloque->Posicion,
//		 bloque->pitch,
//		 bloque->roll,
//		 bloque->P1,
//		 bloque->P2,
//		 bloque->Canula,
//		 bloque->SnoreAudio,
//		 bloque->SnoreCounter,
//		 bloque->DurationMs,
//		 bloque->InterSnoreMs);
//		 //bloque->GlobalWaveformStr);
//
//		}



bool SendMessage()
{
    char *MSJ = ExpressLink_SendMessage(TOPIC_INDEX_DATA, (char *)json_buffer);

    if (MSJ == NULL) {
        // Diagnóstico: Timeout en la UART o colapso del driver
        printf("[ERROR] UART ExpressLink Timeout!\r\n");
        return false;
    }

    if (strstr(MSJ, "OK") != NULL) {
        return true;
    } else {
        // Diagnóstico: El módulo respondió pero con un error (ej. ERR14 NOT CONNECTED)
        printf("[ERROR ExpressLink]: %s\r\n", MSJ);
        return false;
    }
}

bool GetTime()
{
	char  *MSJ;

		MSJ =  ExpressLink_GetTime();
		printf("Tiempo: %s\r\n",MSJ);
		if(strstr(MSJ,"OK date") != NULL)
			{
				return true;
			}
			else{
				return false;
				}
}



uint8_t StateMachineIOT (void)
{
    static uint32_t last_retry_tick = 0;
//    static uint32_t last_acc_tick = 0;



    switch (StateIOT)
    {
    case EXPRESSLINK_STATE_INIT:
        // Intentar inicializar solo cada 1000 ms para no saturar el bus UART
        if ((HAL_GetTick() - last_retry_tick) >= 1000)
        {
            last_retry_tick = HAL_GetTick();
            if (ActiveIoT())
            {
                StateIOT = EXPRESSLINK_STATE_READY;
            }
        }
        break;

    case EXPRESSLINK_STATE_READY:
        // Intentar configurar Wi-Fi cada 2000 ms
        if ((HAL_GetTick() - last_retry_tick) >= 2000)
        {
            last_retry_tick = HAL_GetTick();
            // Uso de '&&' lógico para evaluar de forma segura
            if (SetSSID() && SetPassPhrase())
            {
                StateIOT = EXPRESSLINK_STATE_CONNECTED;
            }
        }
        break;

    case EXPRESSLINK_STATE_CONNECTED:
        // Verificar acelerómetro y conexión
//        StateAcc = TestAcelerometer(&hspi2, GPIOC, Cs_Pin_Pin);

        if (StateConnect() )
        {
            StateIOT = EXPRESSLINK_SATE_THING_NAME;
        }
        break;


    case EXPRESSLINK_SATE_THING_NAME:


        if (GetThingName(thing_name, sizeof(thing_name))) {

        	StateIOT = EXPRESSLINK_SET_TOPIC;
        } else {
        	StateIOT = EXPRESSLINK_STATE_CONNECTED;
        }


    	break;

    case EXPRESSLINK_SET_TOPIC:
        {
            // Ejecución segura de configuración de tópicos
            bool FlagSetTopicStatus = SetTopic(TOPIC_INDEX_STATUS, TOPIC_SUFFIX_STATUS);
            bool FlagSetTopicData   = SetTopic(TOPIC_INDEX_DATA, TOPIC_SUFFIX_DATA);
            bool FlagStartMessage   = StartMessage();

            if (FlagSetTopicStatus && FlagSetTopicData && FlagStartMessage)
            {
                // Inicializar acelerómetro UNA sola vez antes de pasar a pedir la hora
//                InicializacionAcelerometro(&hspi2, GPIOC, Cs_Pin_Pin);
                StateIOT = EXPRESSLINK_SET_TIME;
            }
            else
            {
                StateIOT = EXPRESSLINK_SET_TOPIC;
            }
        }
        break;

    case EXPRESSLINK_SET_TIME:
        // Solicitar la hora mediante temporizador no bloqueante
        if ((HAL_GetTick() - last_retry_tick) >= 1000)
        {
            last_retry_tick = HAL_GetTick();
            if (APP_Time_Request_Parse_Task())
            {
                StateIOT = EXPRESSLINK_STATE_DATA_RECEIVE;
            }
        }
        break;
    case EXPRESSLINK_STATE_DATA_RECEIVE:

//    	uint32_t NumeroInicio = HAL_GetTick();

    	DatoNube_t  DataNube;

    	volatile uint64_t TimeSatap = HAL_GetTick();

    	DataNube.TimeStap                = TimeStampNum(TimeSatap);
    	DataNube.Spo2 					= GlobalORing_t.GlobalSpo2;
        DataNube.GlobalPr 				= GlobalORing_t.GlobalPr;
        DataNube.GlobalBatteryPercent 	= GlobalORing_t.GlobalBatteryPercent;
        DataNube.GlobalSensorState 		= GlobalORing_t.GlobalSensorState;
        DataNube.Posicion 				= Posicion;
        DataNube.pitch 					= pitch;
        DataNube.roll 					= roll;
        DataNube.P1 					= acc_adc1;
        DataNube.P2 					= acc_adc2;
        DataNube.Canula 				= acc_adc3;
        DataNube.SnoreAudio 			= mic1_PSG.Signal.RmsAVG;
			   	   	   	   	   	   	   	  mic1_PSG.Signal.RmsCount   = 0;
			   	   	   	   	   	   	   	  mic1_PSG.Signal.RmsCollect = 0.0;
        DataNube.DurationMs  			= mic1_PSG.Snore.DurationMs;
        DataNube.SnoreCounter 			= mic1_PSG.Snore.SnoreCounter;
        DataNube.InterSnoreMs 			= mic1_PSG.Snore.InterSnoreMs;



        CanulaGlobal = DataNube.Canula;

        //memcpy(DataNube.GlobalWaveformStr, GlobalWaveformStr, sizeof(GlobalWaveformStr));

        //if (FlagDato == 1)
           //{
         //FlagDato = 0;
        Cola_Insertar(DataNube);

    	if (Cola_ObtenerTamaño() >= 1)
    	{
    		DatoNube_t bloque_a_procesar[1];
    						// Extraemos las 4 muestras más viejas de la cola de forma segura
    		if (Cola_ObtenerBloque(bloque_a_procesar, 1))
    		{
				// Generamos el JSON pasándole el arreglo local estructurado
				PreparingMessage (bloque_a_procesar);


				// Saltamos al envío
				StateIOT = EXPRESSLINK_STATE_SEND;

    	   }
    	}

    	break;

    case EXPRESSLINK_STATE_SEND:
    {
        const uint32_t SEND_INTERVAL_MS = 200; // Intervalo mínimo entre envíos
        uint32_t ahora = HAL_GetTick();

        // Respeta un intervalo sin bloquear con HAL_Delay
        if ((ahora - ValAnteriorNumero) < SEND_INTERVAL_MS) {
            break;
        }

        ValAnteriorNumero = ahora;

        uint8_t ValorToma = HAL_GetTick();

        ValorActual =  ValorToma - ValorActual;
//        valorToma2

        StateSendMessage = SendMessage();
//        StateSendMessage = true;
        ValorActual = 0 ;

        if (!StateSendMessage) {
            HAL_GPIO_WritePin(GPIOB, GREEN_LED_Pin, GPIO_PIN_RESET);

            if (!StateConnect()) {
                StateIOT = EXPRESSLINK_STATE_INIT;
                intentos = 0;
            } else if (intentos <= 1) {
                intentos++;
                // Permite reintentar en la siguiente llamada sin esperar otro ciclo completo
                ValAnteriorNumero = ahora - SEND_INTERVAL_MS;
                StateIOT = EXPRESSLINK_STATE_SEND;
            } else {
                StateIOT = EXPRESSLINK_STATE_INIT;
                intentos = 0;
                cola_frente = 0;
                cola_final = 0;
                cola_elementos = 0; // Mantén sincronizado el contador de la cola
            }
        } else {
            HAL_GPIO_TogglePin(GPIOB, GREEN_LED_Pin);
            intentos = 0;
            StateIOT = EXPRESSLINK_STATE_DATA_RECEIVE; // Vuelve a recolectar datos
        }
        break;
    }

    default:
        StateIOT = EXPRESSLINK_STATE_INIT;
        break;
    }

    return StateIOT;
}

void Cola_Insertar(DatoNube_t nueva_muestra) {
    if (cola_elementos < CAPACIDAD_COLA) {
        cola_muestras[cola_final] = nueva_muestra;
        cola_final = (cola_final + 1) % CAPACIDAD_COLA;
        cola_elementos++;
    }
    // Si está llena, ignora el dato para proteger la memoria (evita HardFaults)
}

bool Cola_ObtenerBloque(DatoNube_t *bloque_salida, uint8_t cantidad) {
    if (cola_elementos < cantidad) return false; // No hay suficientes datos aún

    for (uint8_t i = 0; i < cantidad; i++) {
        bloque_salida[i] = cola_muestras[cola_frente];
         cola_frente = (cola_frente + 1) % CAPACIDAD_COLA;
        cola_elementos--;
    }
    return true;
}

uint8_t Cola_ObtenerTamaño(void) {
    return cola_elementos;
}
