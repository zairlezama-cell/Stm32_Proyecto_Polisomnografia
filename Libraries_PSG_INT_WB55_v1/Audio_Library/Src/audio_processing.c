/**
  ******************************************************************************
  * @file    audio_processing.c
  * @brief   Implementación de la cadena de filtrado en cuentas ADC (Counts).
  ******************************************************************************
  */
#include "main.h"
//#include "app_interrupts.h"
#include "audio_processing.h"
#include <math.h>

/* --- CONSTANTES PARA ECUACIONES DE FILTRO IIR --- */
#define PI				3.14159265358979f
#define SQRT_2			1.41421356237309f
#define LOWPASSFILTER	0
#define HIGHPASSFILTER	1
/* --- VARIABLES PARA CONTROL DE REGISTRO DE MICROFONOS --- */
static SnoreMicrophone_t * registered_mics[MAX_SNORE_MIC] = {NULL};
static uint8_t count_mics = 0;

volatile uint32_t time_init;

/**
 *
 */
void Microphone_ADC_Callback(void *hadc, uint8_t adc_buffer_ready) {
	for (uint8_t i = 0; i < count_mics; i++) {
		if (registered_mics[i] != NULL && registered_mics[i]->HandleAdc.ADC == hadc) {
			registered_mics[i]->HandleAdc.BufferReady = adc_buffer_ready;
		}
	}
}


/**
 *
 */
bool BiquadCoefficent_Filter_IIR(float32_t *coeffs_out, float32_t frec_s, float32_t frec_c, bool type) {

	if (frec_c > (frec_s/2)) return false;

	float32_t K 	= tanf((PI * frec_c) / frec_s);
	float32_t K2 	= K * K;
	float32_t norm	= 1.0f + (SQRT_2 * K) + K2;

	if (type) {
		// Coeficientes numerador HPF
		coeffs_out[0] = 1.0f /norm;
		coeffs_out[1] = -2.0f * coeffs_out[0];
		coeffs_out[2] = coeffs_out[0];
	}
	else {
		// Coeficientes numerador LPF
		coeffs_out[0] = K2 / norm;
		coeffs_out[1] = 2.0f * coeffs_out[0];
		coeffs_out[2] = coeffs_out[0];
	}
	// Coeficientes Denominador para CMSIS-DSP
	// NOTA: Se invierte el signo con respecto a la ecuación estandar con -a1 y -a2 de ARM
	coeffs_out[3] = (2.0f *(1.0f - K2)) / norm;				// -a1 de CMSIS
	coeffs_out[4] = -(1.0f - (SQRT_2 * K) + K2) / norm;		// -a2 de CMSIS

	return true;
}

/**
 * @brief  Inicializar el módulo de procesamiento de audio
 */
bool Microphone_Init(SnoreMicrophone_t *mic, SetupMicrophone_t *setup) {
	if (mic == NULL || setup == NULL || count_mics >= MAX_SNORE_MIC) return false;
	// Limpia todas las variables de la estructura
	memset(mic, 0, sizeof(SnoreMicrophone_t));
	// Asigna la configuración establecida
	mic->HandleFilter.FrecHPF 	= setup->FrecHPF;
	mic->HandleFilter.FrecLPF 	= setup->FrecLPF;
	mic->HandleFilter.FrecS		= setup->FrecS;
	mic->Filter.NoiseFloor		= setup->NoiseBase;
	mic->HandleAdc.ADC			= setup->ADC;
#if AUDIO_PROCESSING_DEBUG
	mic->Debug.ToggleFunct		= setup->ToggleFunct;
#endif
    // Establece los coeficientes para el filtro pasa altas.
    if (!BiquadCoefficent_Filter_IIR(&mic->Filter.BiquadCoeffs[0],
    								  mic->HandleFilter.FrecS,
									  mic->HandleFilter.FrecHPF,
									  HIGHPASSFILTER))
    	return false;

    // Establece los coeficientes para el filtro pasa bajas.
    if (!BiquadCoefficent_Filter_IIR(&mic->Filter.BiquadCoeffs[5],
    								  mic->HandleFilter.FrecS,
									  mic->HandleFilter.FrecLPF,
									  LOWPASSFILTER))
    	return false;
    // Inicializar la instancia de CMSIS-DSP con el vector generado dinámicamente.
    arm_biquad_cascade_df1_init_f32(&mic->Filter.BandPass, NUM_STAGES, (float32_t *)mic->Filter.BiquadCoeffs, mic->Filter.BiquadState);
    // Agrega el nuevo modulo al buffer de registro
    registered_mics[count_mics++] = mic;

    return true;
}

/* --- FUNCIONES INLINE AUXILIARES DE FILTRADO (DSP MUESTRA A MUESTRA) --- */

/*
 *
 */
void Microphone_Sensor(SnoreMicrophone_t *mic) {
	 uint32_t primask = __get_PRIMASK();	// Se guarda l estado actual de las interrupciónes
	 __disable_irq();	// Se deshabilitan las interrupciones

	 ADCBufferState_t state = mic->HandleAdc.BufferReady;	//Se guarda localmente el valor de la bandera
	 mic->HandleAdc.BufferReady =  ADC_BUFFER_UNREADY;		//Se limpia la bandera.

	 __set_PRIMASK(primask);	// Se restablecen las interrupciones a su estado anterior.

	if (state == ADC_BUFFER_HALF_READY) {
//AUDIO_DEBUG_TOGGLE(mic);
		// 1. Solo se ejecuta cuando el ADC llena la primera mitad del bloque (0 a AUDIO_BLOCK_SIZE)
		ProcessBlock_Audio(mic, &mic->HandleAdc.DmaBuff[0]);
		ProcessBlock_SnoreDetector(mic);
	}
	if (state == ADC_BUFFER_FULL_READY) {
//AUDIO_DEBUG_TOGGLE(mic);
		// 1. Solo se ejecuta cuando el ADC llena la segunda mitad del bloque (AUDIO_BLOCK_SIZE a AUDIO_BLOCK_SIZE*2]
		ProcessBlock_Audio(mic, &mic->HandleAdc.DmaBuff[AUDIO_BLOCK_SIZE]);
		ProcessBlock_SnoreDetector(mic);
	}
}

/**
 *
 */
void ProcessBlock_Audio(SnoreMicrophone_t *mic, const uint16_t *raw_adc_buff) {
	float32_t max_val 		= 0.0f;
	 uint16_t zcr_count 	= 0;
	   int8_t current_sign 	= 0;
	   int8_t prev_sign 	= mic->Metrics.PrevBlockSign;

	   uint8_t stride = (mic->HandleAdc.ChannelTotal > 0) ? mic->HandleAdc.ChannelTotal : 1;
	   uint8_t ch_idx = mic->HandleAdc.ChannelIndex;

    // 1. Conversión explícita uint16_t -> float32_t + Remover Offset DC (2048)
    for (uint16_t i = 0; i < AUDIO_BLOCK_SIZE; i++)
    	mic->HandleAdc.InputBuffer32[i] = (float32_t)raw_adc_buff[i * stride + ch_idx] - ADC_OFFSET_COUNTS;
    // 2. Filtrado Paso Banda IIR Biquad (25 Hz a 2000 Hz)
    arm_biquad_cascade_df1_f32(&mic->Filter.BandPass, mic->HandleAdc.InputBuffer32, mic->HandleAdc.OutputBuffer32, AUDIO_BLOCK_SIZE);
    // 3. Cálculo de RMS instantáneo del bloque de 16 ms usando CMSIS-DSP
    arm_rms_f32(mic->HandleAdc.OutputBuffer32, AUDIO_BLOCK_SIZE, &mic->Metrics.Rms);

    // 4. Promedio de rms para graficar envolvente de señal de audio
    mic->Signal.RmsCount++;
    mic->Signal.RmsCollect =+ mic->Metrics.Rms;
    mic->Signal.RmsAVG = mic->Signal.RmsCollect / mic->Signal.RmsCount;

    // --- UMBRAL DINÁMICO DE HISTÉRESIS PARA ZCR ---
	// 4. Se adapta a la amplitud del bloque para que el ZCR no suba con el volumen.
	float32_t dynamic_zcr_threshold = mic->Metrics.Rms * DYNAMIC_ZCR_HYSTERESIS;
	if (dynamic_zcr_threshold < BACKGROUND_NOISE)
		dynamic_zcr_threshold = BACKGROUND_NOISE; // Límite inferior para ruido de fondo
    // 5. Cálculo de ZCR, Peak y RMS sobre la señal filtrada
    for (uint16_t i = 0; i < AUDIO_BLOCK_SIZE; i++) {
    	float32_t val = mic->HandleAdc.OutputBuffer32[i];
#ifdef AUDIO_PROCESSING_DEBUG
    	float32_t sample = mic->HandleAdc.OutputBuffer32[i] + ADC_OFFSET_COUNTS;
		if (sample < 0.0f) sample = 0.0f;
		if (sample > ADC_MAX_COUNTS) sample = ADC_MAX_COUNTS;
		AUDIO_DEBUG_SET(mic, pwm_output_buff[i], (uint16_t)sample);
		//mic->Debug.pwm_output_buff[i] = (uint16_t)sample;
#endif
    	//Busqueda de valor pico
    	float32_t abs_val = fabsf(val);
    	if (abs_val > max_val) max_val = abs_val;
		// Detectar signo con histeresis
    	current_sign = (val > dynamic_zcr_threshold) ? 1: (val < -dynamic_zcr_threshold) ? -1: current_sign;
		//Evaluar cambio de polaridad
		if (current_sign != 0 && prev_sign != 0 && current_sign != prev_sign)
			zcr_count++;
		// Actualiza el estado del signo anterior
		prev_sign = (current_sign != 0) ? current_sign: prev_sign;
    }
    // Actualización del ultimo signo del bloque
    mic->Metrics.PrevBlockSign = prev_sign;
    //Se guarda el valor pico maximo del bloque
    mic->Metrics.Peak = max_val;
    // Se guarda el número de cruces por cero del bloque
    mic->Metrics.Zcr = zcr_count;

#ifdef AUDIO_PROCESSING_DEBUG
	// 6. Reconstrucción para la salida PWM (Monitoreo)
	for (int i = 0; i < AUDIO_BLOCK_SIZE; i++) {
		float32_t sample = mic->HandleAdc.OutputBuffer32[i] + ADC_OFFSET_COUNTS;
		if (sample < 0.0f) sample = 0.0f;
		if (sample > ADC_MAX_COUNTS) sample = ADC_MAX_COUNTS;
		AUDIO_DEBUG_SET(mic, pwm_output_buff[i], (uint16_t)sample);
		//mic->Debug.pwm_output_buff[i] = (uint16_t)sample;
	}

#endif
}

/*
 *
 */
void ProcessBlock_SnoreDetector(SnoreMicrophone_t *mic) {
    // Umbrales adaptativos con histéresis
	float32_t s_noise_floor				= mic->Filter.NoiseFloor;
	float32_t start_threshold 			= s_noise_floor * STARTUP_NOISE_THRESHOLD; // Umbral para arrancar evento
	float32_t keep_threshold  			= s_noise_floor * KEEP_NOISE_THRESHOLD; 	 // Umbral para mantener el evento activo

	 uint8_t s_block_count_quiet_valid  = mic->HandleSnore.CountBlockValidQuiet; //Compensación de una pausa dentro deun eventro valido
	 uint32_t s_block_count_event_valid = mic->HandleSnore.CountBlockValidTotal; //Contador de bloques de un evento valido (incluye bloques de pausa dentro del evento)
     uint32_t s_block_count_invalid	   	= mic->HandleSnore.CountBlockInvalid;     // Tiempo en silencio antes del evento activo.
    float32_t s_peak_rms 			   	= mic->HandleSnore.PeakRms;
    float32_t s_peak_rms_quiet			= mic->HandleSnore.PeakRmsQuiet;
    float32_t s_sum_squares 		   	= mic->HandleSnore.SumSquares;
    float32_t s_accumulated_papr       	= mic->HandleSnore.AccumPapr;
    float32_t s_accumulated_zcr        	= mic->HandleSnore.AccumZcr;

    float32_t s_sum_squares_quiet 	   	= mic->HandleSnore.SumSquaresQuiet;
    float32_t s_accumulated_quiet_papr 	= mic->HandleSnore.AccumPaprQuiet;
    float32_t s_accumulated_quiet_zcr  	= mic->HandleSnore.AccumZcrQuiet;

    float32_t s_value_peak 				= mic->Metrics.Peak;
    float32_t s_value_rms  				= mic->Metrics.Rms;
    float32_t s_value_zcr  				= mic->Metrics.Zcr;

    int8_t prev_block_sign				= mic->Metrics.PrevBlockSign;

AUDIO_DEBUG_SET(mic, floor_noise_start, start_threshold);
AUDIO_DEBUG_SET(mic, floor_noise_keep, keep_threshold);

	// 1. Cálculo de PAPR del bloque actual
	float32_t block_papr = (s_value_rms > 1.0f) ?
						   (s_value_peak / s_value_rms) : 0.0f;

AUDIO_DEBUG_SET(mic, papr_block, block_papr);

	// Determinamos qué umbral aplicar según si ya estamos dentro de un evento o no
	float32_t current_energy_threshold = (s_block_count_event_valid == 0) ?
										  start_threshold : keep_threshold;

AUDIO_DEBUG_SET(mic, threshold, current_energy_threshold);

	// 2. Criterio de bloque cándidato a ronquido:
	// - Energia por encima del umbral.
	// - ZCR dentro de rango de baja freceucnia (<= 45 cruces de 256 muestras)
	// - PAPR de bloque no impulsuvo (< 5.5 descarta clics/golpes).
	bool is_valid_block = 	(s_value_rms >= current_energy_threshold) &&
							(s_value_zcr >= RANG_ZCR_MIN && s_value_zcr <= RANG_ZCR_MAX) &&
							(block_papr < RANG_PAPR_MAX && block_papr > RANG_PAPR_MIN);


AUDIO_DEBUG_SET(mic, block_valid, is_valid_block);

	// 3. Criterio de artefacto o ruido externo (golpe, voz, tos)
	bool is_external_noise = (block_papr > PAPR_THRESHOLD) && (s_value_rms > (start_threshold * NOISE_FLOOR_THRESHOLD));

AUDIO_DEBUG_SET(mic, noise_extern, is_external_noise);

    if (is_valid_block) {
    	s_block_count_event_valid += s_block_count_quiet_valid + 1;
		s_accumulated_zcr 		  += s_value_zcr + s_accumulated_quiet_zcr;
		s_accumulated_papr 		  += block_papr + s_accumulated_quiet_papr;
        s_sum_squares 			  += (s_value_rms * s_value_rms) + s_sum_squares_quiet;

        if (s_value_rms > s_peak_rms && s_value_rms > s_peak_rms_quiet)
        	s_peak_rms = s_value_rms;
        else if(s_peak_rms_quiet > s_peak_rms)
        		s_peak_rms = s_peak_rms_quiet;
        // Limpieza de acumuladores de pausa
        s_block_count_quiet_valid = 0;
        s_accumulated_quiet_zcr	  = 0;
        s_accumulated_quiet_papr  = 0;
        s_peak_rms_quiet		  = 0;
        s_sum_squares_quiet 	  = 0;
    }
    else if (is_external_noise) {
        // Reiniciar acumulador de bloques validos.
    	s_block_count_event_valid = 0;
		// Se limpia el acumulador de pausas dentro de ronquido para nuevo evento.
		s_block_count_quiet_valid = 0;
		// Reinicio del contador de bloques en silencio.
		s_block_count_invalid = 0;
		// Reiniciar acumuladores para el siguiente evento
		s_accumulated_zcr   = 0.0f;
		s_accumulated_papr	= 0.0f;
		s_peak_rms			= 0.0f;
		s_sum_squares		= 0.0f;
		// Reinicio de acumladores de pausa
		s_accumulated_quiet_zcr  = 0.0f;
		s_accumulated_quiet_papr = 0.0f;
		s_peak_rms_quiet		 = 0.0f;
		s_sum_squares_quiet		 = 0.0f;
		// Se elimina el estado del signo del bloque anterior porque no es valido.
		prev_block_sign	= 0;
    }
    else {

AUDIO_DEBUG_SET(mic, valid_count, s_block_count_event_valid);

		if (s_block_count_event_valid > 0 && s_block_count_quiet_valid < STEADY_SILENCE_BLOCKS) {
			s_block_count_quiet_valid++;

AUDIO_DEBUG_SET(mic, quiet_valid, s_block_count_quiet_valid);

			s_accumulated_quiet_zcr  += s_value_zcr;
			s_accumulated_quiet_papr += block_papr;
			s_sum_squares_quiet 	 += (s_value_rms * s_value_rms);

			if (s_value_rms > s_peak_rms_quiet)
				s_peak_rms_quiet = s_value_rms;
		}

    	//CONDICIONAL POR BLOQUES (esto equivale al minimo en ms 30 *16 = 480ms && 187 * 16 = 2992ms)
		else if (s_block_count_event_valid > MIN_EVENT_BLOCKS && s_block_count_event_valid <= MAX_EVENT_BLOCKS) {
        	// Cálculo de métricas promedio del evento completo
        	float32_t avg_zcr = (float32_t)s_accumulated_zcr / s_block_count_event_valid;

AUDIO_DEBUG_SET(mic, zcr_avg, avg_zcr);

        	float32_t avg_papr = s_accumulated_papr / s_block_count_event_valid;

AUDIO_DEBUG_SET(mic, papr_avg, avg_papr);

        	//Filtro de conjunto: El promedio del evento debe tener ZCR de ronquido y PAPR consistente
			if (avg_zcr >= AVG_ZCR_MIN && avg_zcr <= AVG_ZCR_MAX && avg_papr >= AVG_PAPR_MIN) {
				// Se acaba de cerrar una ráfaga de ruido: EVALUAR CONJUNTO DE BLOQUES
				mic->Snore.SnoreCounter++; //Contador de eventos valalidos
				mic->Snore.DurationMs	  = s_block_count_event_valid * BLOCK_TIME_MS;
				mic->Snore.InterSnoreMs   = (s_block_count_invalid + s_block_count_quiet_valid) * BLOCK_TIME_MS;
				mic->Snore.PeakRms		  = s_peak_rms;
				mic->Snore.AvgRms		  = sqrtf(s_sum_squares / s_block_count_event_valid);
				mic->Snore.IsValid		  = true; // Señal alto el tiempo de duración del evento (visualización en Dashboard)
				mic->Snore.TimePinHigh 	  = HAL_GetTick(); 	// Contador de tiempo de señal en alto, lo que duró el evento valido.
// Pin alto, el tiempo de duración del vento, al detectar un evento de ronquido (visualización osciloscopio).
AUDIO_DEBUG_PINHIGH(mic, GPIO_PIN_SET);//HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_SET);
				// Reinicio del contador de bloques en silencio.
				s_block_count_invalid = 0;
        	}
			// Reiniciar acumuladores para el siguiente evento
			s_block_count_event_valid = 0;
			// Reinicio de pausa dentro de ronquido
			s_block_count_quiet_valid = 0;
			// Reiniciar acumuladores para el siguiente evento
			s_accumulated_zcr   = 0.0f;
			s_accumulated_papr	= 0.0f;
			s_peak_rms			= 0.0f;
			s_sum_squares		= 0.0f;
			// Reinicio de acumladores de pausa
			s_accumulated_quiet_zcr = 0.0f;
			s_accumulated_quiet_papr = 0.0f;
			s_sum_squares_quiet		 = 0.0f;
			// Reinicio de signo del bloque anterior pra nuevo evento.
			prev_block_sign	 	= 0;
        }
		else if (s_block_count_event_valid > 0) {
        	// Se suma el tiempo del evento activo que no cubre el tiempo minimo.
        	s_block_count_invalid += s_block_count_event_valid;
        	// Reiniciar acumulador de bloques validos.
        	s_block_count_event_valid = 0;
        	// Reiniciar acumuladores para el siguiente evento
			s_accumulated_zcr   = 0.0f;
			s_accumulated_papr	= 0.0f;
			s_peak_rms			= 0.0f;
			s_sum_squares		= 0.0f;
			// Se limpia el acumulador de pausas dentro de ronquido para nuevo evento.
			s_block_count_quiet_valid = 0;
			// Reinicio de acumuladores de pausa para el siguiente evento
			s_accumulated_quiet_zcr  = 0.0f;
			s_accumulated_quiet_papr = 0.0f;
			s_sum_squares_quiet		 = 0.0f;
			// Se elimina el estado del signo del bloque anterior porque no es valido.
			prev_block_sign	 	= 0;
        }
		else {
            // Silencio prolongado: actualizar piso de ruido de forma lenta
            if (s_value_rms > s_noise_floor && s_noise_floor < NOISE_FLOOR_SLOW)
            	s_noise_floor += 0.05f;
            if (s_value_rms < s_noise_floor && s_noise_floor > NOISE_FLOOR_FAST)
            	s_noise_floor -= 0.05f;
            // Acumulamos el tiempo de silencio inter-evento
            s_block_count_invalid++;
			// Reiniciar acumuladores para el siguiente evento
            s_block_count_event_valid = 0;
			// Reiniciar acumuladores para el siguiente evento
			s_accumulated_zcr   = 0.0f;
			s_accumulated_papr	= 0.0f;
			s_peak_rms			= 0.0f;
			s_sum_squares		= 0.0f;
			// Se elimina el estado del signo del bloque anterior porque no es valido.
			prev_block_sign	 	= 0;
        }
    }
    mic->HandleSnore.AccumPapr			   	= s_accumulated_papr;
    mic->HandleSnore.CountBlockValidTotal 	= s_block_count_event_valid ;
	mic->Filter.NoiseFloor	 			   	= s_noise_floor;
    mic->HandleSnore.CountBlockValidQuiet 	= s_block_count_quiet_valid;
  	mic->HandleSnore.AccumZcrQuiet 		   	= s_accumulated_quiet_zcr;
	mic->HandleSnore.AccumZcr			   	= s_accumulated_zcr;
 	mic->HandleSnore.AccumPaprQuiet  	   	= s_accumulated_quiet_papr;
   	mic->HandleSnore.AccumPapr 				= s_accumulated_papr;
	mic->HandleSnore.SumSquaresQuiet 		= s_sum_squares_quiet;
	mic->HandleSnore.SumSquares 			= s_sum_squares;
	mic->Metrics.PrevBlockSign 				= prev_block_sign;
	mic->HandleSnore.PeakRms				= s_peak_rms;
	mic->HandleSnore.PeakRmsQuiet			= s_peak_rms_quiet;
	mic->HandleSnore.CountBlockInvalid		= s_block_count_invalid;
}

/**
 *
 */
void Microphone_EventSignal(SnoreMicrophone_t *mic) {
	// Pin bajo al terminar el tiempo de evento de ronquido
	if (mic->Snore.IsValid) {
		if ((HAL_GetTick() - mic->Snore.TimePinHigh) >= mic->Snore.DurationMs) {
AUDIO_DEBUG_PINHIGH(mic, GPIO_PIN_RESET);
			//HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_RESET);
			mic->Snore.IsValid = false;
		}
	}
}

/**
 * @ Ejecuta el proceso completo de evaluación de audio para detección de ronquido
 */
void Microphone_Module(SnoreMicrophone_t *mic) {
	// Revisa el estado de la señal del evento actual.
	Microphone_EventSignal(mic);
	// Procesa el audio detectado en busca de un evento de ronquido.
	Microphone_Sensor(mic);
}
