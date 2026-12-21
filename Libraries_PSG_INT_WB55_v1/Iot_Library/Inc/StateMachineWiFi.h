

#include <string.h>
#include "stdbool.h"
#include "Expresslink.h"
#include <stdint.h>
#include <stdio.h>
//#include "main.h"


#define TOPIC_INDEX_DATA    1 // Índice 1: Usado para la telemetría periódica (Presión/Temp).
#define TOPIC_INDEX_STATUS  2 // Índice 2: Usado para mensajes de estado (Init, Error, etc.).


#define TOPIC_SUFFIX_BUSINESS   "MEDIKRON_LABS/"
#define TOPIC_SUFFIX_DEVICE   "ANILLO2/"
#define TOPIC_SUFFIX_DATA   "/data"

#define TOPIC_SUFFIX_STATUS "/status"

//#define ThingName "7789e26d-fe74-40f2-8cd5-6dbe061094f6"

static const char *const PING_PAYLOAD = "{\"status\":\"Prueba de inicio central \"}\n";


#define CAPACIDAD_COLA 16

typedef struct{
	uint64_t TimeStap;
	uint8_t Spo2;
	uint16_t GlobalPr;
	uint8_t  GlobalBatteryPercent;
	bool  GlobalSensorState;
	uint8_t  Posicion;
	int8_t pitch;
	int8_t roll;
	float P1;
	float P2;
	float Canula;
	float SnoreAudio;
	uint32_t SnoreCounter;
	uint32_t DurationMs;
	uint32_t InterSnoreMs;
	char GlobalWaveformStr[512];
}DatoNube_t;


uint8_t StateMachineIOT (void);
bool SendDataWIFI (void);
void Cola_Insertar(DatoNube_t nueva_muestra);
bool Cola_ObtenerBloque(DatoNube_t *bloque_salida, uint8_t cantidad);
uint8_t Cola_ObtenerTamaño(void);
