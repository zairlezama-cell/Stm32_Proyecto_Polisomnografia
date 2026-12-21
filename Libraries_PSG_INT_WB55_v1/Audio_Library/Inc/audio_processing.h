/**
  ******************************************************************************
  * @file    audio_processing.h
  * @brief   Módulo de procesamiento digital de señales acústicas en cuentas ADC.
  * @details Diseñado para trabajar con DMA Double Buffering en STM32U5.
  *          Procesa muestras centradas en cero (counts) y mantiene alta eficiencia
  *          mediante un único bucle de procesamiento Muestra a Muestra.
  ******************************************************************************
  */

#ifndef AUDIO_PROCESSING_H
#define AUDIO_PROCESSING_H

#include <stdint.h>
#include <stdbool.h>
#include "main.h"
#include "arm_math.h" /* Integración del motor CMSIS-DSP */

/* --- CANTIDAD DE MICRÓFONOS MAXIMA PERMITIDA REGISTRAR --- */
//	Depende del número de ADCs y pines disponibles de MCU
#define MAX_SNORE_MIC		2

/* --- CONFIGURACIÓN DEL SISTEMA DE AUDIO --- */
#define AUDIO_FS            16000.0f  /* Frecuencia de muestreo (Hz) */
#define AUDIO_T				(1.0f / AUDIO_FS)
#define AUDIO_BLOCK_SIZE    256      /* Tamaño del bloque de audio (N muestras) */
#define HPF_FC_MIC1			  25.0f
#define LPF_FC_MIC1			2000.0f
/* Cálculo de tiempo en milisegundos por bloque */
#define BLOCK_TIME_MS				(1000 * (float)AUDIO_T * (float)AUDIO_BLOCK_SIZE)
#define NUM_STAGES 2   // 1 Biquad HPF + 1 Biquad LPF
/* --- PARÁMETROS DEL ADC / DAC (PWM) --- */
#define ADC_OFFSET_COUNTS   2048.0f   /* Offset nominal DC de 12 bits (VCC / 2) */
#define ADC_MAX_COUNTS      4095.0f   /* Valor máximo de 12 bits */
/* --- PARAMETROS DE SONIDO --- */
#define BACKGROUND_NOISE	15.0f 	// Banda de ruido
#define DYNAMIC_ZCR_HYSTERESIS	0.30f	// Histeresis dinamica para cruce por cero
#define STARTUP_NOISE_THRESHOLD 2.2f
#define KEEP_NOISE_THRESHOLD	1.3f
/* --- RANGOS DE ZCR DE BAJA FRECEUCENIA --- */
#define RANG_ZCR_MIN	10
#define RANG_ZCR_MAX	30
/* --- RANGO DE PAPR NO IMPULSIVO --- */
#define RANG_PAPR_MIN	2.4f
#define RANG_PAPR_MAX	5.5f
/* --- LIMITES DE RUIDO ESTERNO --- */
#define PAPR_THRESHOLD			6.5f
#define NOISE_FLOOR_THRESHOLD	6.0f
/* --- TOLERANCIA DE BLOQUES DE SILENCIO --- */
#define STEADY_SILENCE_BLOCKS 10
/* --- RANGO DE BLOQUES POR EVENTO --- */
#define MIN_EVENT_BLOCKS	 30		// 16ms *  30 =   48ms
#define MAX_EVENT_BLOCKS	187		// 16ms * 187 = 2992ms
/* --- LIMITES DEL PRMEDIO DE ZCR Y PAPR --- */
#define AVG_ZCR_MIN		13.0f
#define AVG_ZCR_MAX		30.0f
#define AVG_PAPR_MIN		 2.7f
/* --- ACTUALIZACIÓN D PISO DE RUIDO --- */
#define NOISE_FLOOR_INIT_MIC1	100.0f
#define NOISE_FLOOR_SLOW	160.0f
#define NOISE_FLOOR_FAST	70.0f
/* --- CONFIGURACIÓN DE DEPURACIÓN DE HARDWARE --- */
/*        (0: Desactivado | 1: Activado)           */
#ifndef AUDIO_PROCESSING_DEBUG
#define AUDIO_PROCESSING_DEBUG	1
#endif

#if defined(AUDIO_PROCESSING_DEBUG) && (AUDIO_PROCESSING_DEBUG == 1)
	/* El usuario o el main.h define la accion de depuración requerida */
	#define AUDIO_DEBUG_SET(mic, fiel, val)		((mic)->Debug.fiel = (val))
	#define AUDIO_DEBUG_TOGGLE(mic)\
	do {\
		if ((mic)->Debug.ToggleFunct != NULL) \
			(mic)->Debug.ToggleFunct(); \
	} while(0)

	#define AUDIO_DEBUG_PINHIGH(mic, state)\
	do {\
		if ((mic)->Debug.PinHighFunct != NULL) \
			(mic)->Debug.PinHighFunct(state); \
	} while(0)

#else
	#define AUDIO_DEBUG_SET(mic, fiel, val)		((void)0)
	#define AUDIO_DEBUG_TOGGLE(mic)				((void)0)
	#define AUDIO_DEBUG_PINHIGH(mic, state)		((void)0)
#endif

#ifdef AUDIO_PROCESSING_DEBUG

/* 1. Tipo de función callback opcional para Debug/Toggle de Hardware */
typedef void (*FunctToggle_t)(void);
typedef void (*FunctPinHighEvent_t)(GPIO_PinState state);

/**
  * @brief Estructura de telemetría y monitoreo para depuración en vivo.
  */
typedef struct {
	   float32_t floor_noise_start;
	   float32_t floor_noise_keep;
	   float32_t zcr_avg;
	   float32_t papr_avg;
	   float32_t papr_block;
	   float32_t threshold;
	    uint32_t valid_count;
	    uint16_t pwm_output_buff[AUDIO_BLOCK_SIZE*2];
	     uint8_t quiet_valid;
	  	    bool block_valid;
	  	    bool noise_extern;
	FunctToggle_t ToggleFunct;	/* Hook de Hardware: Puntero a la función de toggle de GPIO */
	FunctPinHighEvent_t PinHighFunct;
} BlockDebug_t;

#endif

/**
 * @brief Estructura de parametros para el procesamiento de bloque de ronquido.
 */
typedef struct {
	 uint32_t CountBlockValidTotal;
	  uint8_t CountBlockValidQuiet;
	 uint32_t CountBlockInvalid;
	float32_t PeakRms;
	float32_t PeakRmsQuiet;
	float32_t SumSquares;
	float32_t SumSquaresQuiet;
	float32_t AccumPapr;
	float32_t AccumZcr;
	float32_t AccumPaprQuiet;
	float32_t AccumZcrQuiet;
}SnoreHandle_t;

/*
 * @brief Estructura de metricas para evaluar bloque de ronquido
 */
typedef struct {
	float32_t Rms;
	float32_t Peak;
	 uint16_t Zcr; // Zero Crossing Rate con banda de histeresis
	   int8_t PrevBlockSign;
} BlockMetrics_t;

/**
 * @brief Estructura para muestreo de señal dashboard
 *
 */
typedef struct {

	 uint16_t RmsCount;
	float32_t RmsCollect;
	float32_t RmsAVG;
}SignalDashboard_t;

/* --- ESTRUCTURA DE EVENTO REGISTRADO --- */
typedef struct {
	uint32_t  DurationMs;     	/* Duración total del evento (ms) */
	uint32_t  InterSnoreMs;	/* Tiempo de silencio desde el último ronquido (clave para Apneas) */
	uint32_t  SnoreCounter; 	/* Contador de eventos de 16 ms */
	bool      IsValid;         /* Flag de evento listo para consumo/registro */
    float32_t PeakRms;      	/* Registrador de pico RMS maximo del evento */
    float32_t AvgRms;      	/* RMS acumulado global del evento completo */
    uint32_t  TimePinHigh;	/* Marca de tiempo de inicio en el que el pin se mantiene en alto (se maniene en el alto el mismo tiempo de duración del evento)*/
} SnoreEvent_t;

typedef arm_biquad_casd_df1_inst_f32 filter_config_t;
/**
 *
 */
typedef enum {
	// Banderas de interrupción
	ADC_BUFFER_UNREADY 		= 0,
	ADC_BUFFER_HALF_READY,
	ADC_BUFFER_FULL_READY
}ADCBufferState_t;

/**
 *
 */
typedef struct {
		void 					*ADC;	/* Puntero genérico al handle del ADC (opaco para la librería) */
	volatile ADCBufferState_t 	BufferReady;
			 uint8_t			ChannelIndex; 	/* 0 si es canal único o posición de Scan Mode (1 por defecto) */
			 uint8_t 			ChannelTotal;	/* Cntidad de canales multiplexados en este ADC (1 por defecto) */
			 uint16_t 			DmaBuff[AUDIO_BLOCK_SIZE * 2];
			 float32_t 			InputBuffer32[AUDIO_BLOCK_SIZE];
			 float32_t 			OutputBuffer32[AUDIO_BLOCK_SIZE];
}ADCHandle_t;

/**
 *
 */
typedef struct {
	float32_t FrecS;
	float32_t FrecLPF;
	float32_t FrecHPF;
}FilterHandle_t;

/**
 *
 */
typedef struct {
	float32_t 		BiquadState[4 * NUM_STAGES];
	float32_t 		BiquadCoeffs[5 * NUM_STAGES];
	filter_config_t BandPass;
	float32_t 		NoiseFloor;
}FilterCMSIS_DSP;

/**
 *
 */
typedef struct {
			 float32_t FrecS;
			 float32_t FrecLPF;
			 float32_t FrecHPF;
			 float32_t NoiseBase;
	void 			   *ADC;
			 uint8_t   ChannelIndex;
			 uint8_t   ChannelTotal;
#if AUDIO_PROCESSING_DEBUG
	     FunctToggle_t       ToggleFunct;
	     FunctPinHighEvent_t PinHighFunct;
#endif
}SetupMicrophone_t;

/**
 *
 */
typedef struct {
	FilterHandle_t  HandleFilter;	// Configuración de filtros.
	FilterCMSIS_DSP Filter;			// Respuesta de filtro (coeficintes y banda de paso).
	ADCHandle_t     HandleAdc;		// Configuración y vinvulación del ADC.
	BlockMetrics_t 	Metrics;		// Parametros de evaluación para cada bloque
	SnoreHandle_t 	HandleSnore;	// Parámetros de evaluación para evento de ronquido
	SnoreEvent_t 	Snore;			// Datos de salida de cada evento de ronquido
	SignalDashboard_t Signal;		// Señal de ronquido para graficar en dashboard.
#if AUDIO_PROCESSING_DEBUG
		 BlockDebug_t	Debug;	/* Instancia de debug por cada micrófono */
#endif
}SnoreMicrophone_t;

/* --- FUNCIONES PÚBLICAS DE LA API --- */

/**
 *
 */
void Microphone_ADC_Callback(void *hadc, uint8_t adc_buffer_ready);

/**
 *
 */
bool Microphone_Init(SnoreMicrophone_t *mic, SetupMicrophone_t *setup);

/**
 * @brief Gestiona el control de las interrupciones del ADC con DMA
 *
 */
void Microphone_Sensor(SnoreMicrophone_t *mic);

/**
  * @brief Procesa un bloque de audio, genera la salida PWM y calcula el RMS instantáneo.
  * @param raw_adc_buffer Puntero a la mitad correspondiente del búfer del ADC (256 muestras).
  * @param out_pwm Puntero al búfer de salida para el Timer PWM.
  * @return float32_t Valor RMS en volts/cuentas de la señal filtrada en el bloque de 16 ms.
  */
void ProcessBlock_Audio(SnoreMicrophone_t *mic, const uint16_t *raw_adc_buff);

/**
  * @brief Procesa el RMS de un bloque de 16 ms y actualiza la máquina de estados.
  * @param mic, propiedades de objeto a evaluar.
  */
void ProcessBlock_SnoreDetector(SnoreMicrophone_t *mic);

/**
 * @brief Cambia el estado de la señal del evento de ronquido valido
 * 		  tras cumplir con el tiempo de duración del evento.
 */
void Microphone_EventSignal(SnoreMicrophone_t *mic);

/**
 * @brief Ejecuta el proceso completo de evaluación de audio para detección de ronquido
 */
void Microphone_Module(SnoreMicrophone_t *mic);

#endif /* AUDIO_PROCESSING_H */
