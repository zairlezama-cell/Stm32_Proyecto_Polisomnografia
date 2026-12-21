 /**
 *****************************************************************************
 * @file 	Microphone_ADC_Callback.c
 * @brief	Callbacks Implementations to ADC DMA Interrupts of microphone PSG.
 *****************************************************************************
 */
/* ---------- Includes ---------- */
#include "stm32wbxx_hal.h"
#include "audio_processing.h"
#include "app_conf.h"
#include "stm32_seq.h"
/* ----------- Externs ----------- */
extern SnoreMicrophone_t mic1_PSG;
extern volatile float acc_adc1;
extern volatile float acc_adc2;
extern volatile float acc_adc3;
/**
 * @brief Callback for when the first half of the DMA buffer is filled
 */
void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef * hadc) {
	/* Busca automaticmanete a que microfono petenece la interrupción */
	Microphone_ADC_Callback(hadc, ADC_BUFFER_HALF_READY);
	/* Indicar al secuenciador que el bloque inferior de audio está listo para procesar en segundo plano*/
	UTIL_SEQ_SetTask(1 << CFG_TASK_AUDIO_PROCESS_ID, CFG_SCH_PRIO_0);
}

/**
 * @brief Callback for the second half of the DMA buffer is filled
 */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef * hadc) {
	/* Busca auntomaticamnete a que micrófono pertenece la interrupción */
	Microphone_ADC_Callback(hadc, ADC_BUFFER_FULL_READY);
	/* Indica al secuenciador que el bloque superior de audio está listo para procesar en segundo plano*/
	UTIL_SEQ_SetTask(1 << CFG_TASK_AUDIO_PROCESS_ID, CFG_SCH_PRIO_0);
}

/**
 * @brief Callback de fin de conversión inyectada (Hardware Interrupt)
 */
void HAL_ADCEx_InjectedConvCpltCallback(ADC_HandleTypeDef* hadc) {
	if (hadc->Instance == ADC1) {
		// Leer los valores de los registros inyectados de hardware
		volatile int16_t Volt0  = HAL_ADCEx_InjectedGetValue(hadc, ADC_INJECTED_RANK_1);
		acc_adc1 = Volt0 * 3.3 /4096;
		volatile int16_t Volt1  = HAL_ADCEx_InjectedGetValue(hadc, ADC_INJECTED_RANK_2);
		acc_adc2 = Volt1 * 3.3 /4096;

		volatile int16_t Volt2  = HAL_ADCEx_InjectedGetValue(hadc, ADC_INJECTED_RANK_3);
		acc_adc3 = Volt2 * 3.3 /4096;

		// Notificar al secuecniador que hay datos nuevos de los sensores para procesar
		UTIL_SEQ_SetTask(1 << CFG_TASK_SENSORS_PROCESS_ID, CFG_SCH_PRIO_1);
	}
}

///**
// *
// */
//void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {
//    if (htim->Instance == TIM17) { // O el timer configurado a 16 kHz
//        static uint16_t sample_idx = 0;
//        // Envía la muestra actual del buffer procesado al canal PWM
//        __HAL_TIM_SET_COMPARE(&htim16, TIM_CHANNEL_1, mic1_PSG.Debug.pwm_output_buff[sample_idx]);
//
//        sample_idx++;
//        if (sample_idx >= AUDIO_BLOCK_SIZE) {
//            sample_idx = 0; // Reinicia al inicio del bloque de audio
//        }
//    }
//}
