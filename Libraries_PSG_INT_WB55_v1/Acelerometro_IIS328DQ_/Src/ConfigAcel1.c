/**
 **********************************************************************************************
 *
 **********************************************************************************************
 */

#include "CofigAcel.h"
#include <math.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif
#define ADXL345_SENSITIVITY_FULL_RES 0.0039f

 float pitch = 0.0;
 float roll = 0.0;

 volatile int16_t x_val, y_val, z_val;

#if _IIS328DQ_
bool TestAcelerometer(SPI_HandleTypeDef* Spi, GPIO_TypeDef* CS_Port, uint16_t CS_Pin) {
    uint8_t tx_buf[2] = { 0x0F | 0x80, 0x00 }; // WHO_AM_I con lectura
    uint8_t rx_buf[2] = { 0 };


    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
    HAL_Delay(100);
    HAL_SPI_TransmitReceive(Spi, tx_buf, rx_buf, 2, 100);
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

//    printf("RX:%x-%x \r\n",rx_buf[0],rx_buf[1]);

    return (rx_buf[1] == 0x32);

}

void InicializacionAcelerometro(SPI_HandleTypeDef* Spi, GPIO_TypeDef* CS_Port, uint16_t CS_Pin) {
    uint8_t config_reg1[2] = { REG_CTRL_REG1 & 0x7F, 0x27 }; // Normal 50Hz, XYZ ON
//    uint8_t config_reg4[2] = { REG_CTRL_REG4 & 0x7F, 0x80 }; // BDU ON

    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
    HAL_SPI_Transmit(Spi, config_reg1, 2, 100);
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

//    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
//    HAL_SPI_Transmit(Spi, config_reg4, 2, 100);
//    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);
}

//HeadPosition_t CalculaPosicion(SPI_HandleTypeDef* Spi, GPIO_TypeDef* CS_Port, uint16_t CS_Pin) {
//    static float acc_x_filt = 0.0f, acc_y_filt = 0.0f, acc_z_filt = 0.0f;
//    static HeadPosition_t ultima_posicion = POS_DESCONOCIDA;
//
//    uint8_t read_cmd = REG_OUT_X_L | SPI_READ | SPI_AUTO_INC;
//    uint8_t tx_buf[7] = { read_cmd, 0, 0, 0, 0, 0, 0 };
//    uint8_t rx_buf[7] = { 0 };
//
//    // 1. Asegurar estado alto en CS por si quedó flotando/bajo por ruido
//    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);
//
//    // 2. Transmisión SPI con detección de errores
//    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
//    HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(Spi, tx_buf, rx_buf, 7, 2);
//    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);
//
//    // 3. SI OCURRIÓ UN ERROR SPI: Limpiar flags y recuperar el periférico
//    if (status != HAL_OK) {
//        // Limpiar el flag de Overrun (OVR) y restablecer el estado de HAL SPI
//        __HAL_SPI_CLEAR_OVRFLAG(Spi);
//        __HAL_SPI_CLEAR_FREFLAG(Spi);
//        Spi->State = HAL_SPI_STATE_READY;
//        Spi->ErrorCode = HAL_SPI_ERROR_NONE;
//
//        // Opcional: Re-inicializar el sensor si el bus se bloqueó por completo
//        // InicializacionAcelerometro(Spi, CS_Port, CS_Pin);
//
//        return ultima_posicion; // Devuelve el último dato válido sin congelar nada
//    }
//
//    // 4. Recomposición de datos (Solo si la lectura fue exitosa HAL_OK)
//    int16_t x_raw = ((int16_t)((rx_buf[2] << 8) | rx_buf[1])) >> 4;
//    int16_t y_raw = ((int16_t)((rx_buf[4] << 8) | rx_buf[3])) >> 4;
//    int16_t z_raw = ((int16_t)((rx_buf[6] << 8) | rx_buf[5])) >> 4;
//
//    float acc_x = (float)x_raw / LA_SENSITIVITY_2G;
//    float acc_y = (float)y_raw / LA_SENSITIVITY_2G;
//    float acc_z = (float)z_raw / LA_SENSITIVITY_2G;
//
//    // Filtro IIR
//    acc_x_filt = (ALPHA * acc_x) + ((1.0f - ALPHA) * acc_x_filt);
//    acc_y_filt = (ALPHA * acc_y) + ((1.0f - ALPHA) * acc_y_filt);
//    acc_z_filt = (ALPHA * acc_z) + ((1.0f - ALPHA) * acc_z_filt);
//
//    // Ángulos
//     pitch = atan2f(acc_x_filt, sqrtf(acc_y_filt * acc_y_filt + acc_z_filt * acc_z_filt)) * (180.0f / M_PI);
//     roll  = atan2f(acc_y_filt, acc_z_filt) * (180.0f / M_PI);
//
//    // Postura
//    HeadPosition_t head_position = POS_DESCONOCIDA;
//    if (pitch > 45.0f || pitch < -45.0f) {
//        head_position = POS_ERGUIDO;
//    } else if (roll > -45.0f && roll < 45.0f) {
//        head_position = POS_SUPINO;
//    } else if (roll >= 45.0f && roll < 135.0f) {
//        head_position = POS_LATERAL_DER;
//    } else if (roll <= -45.0f && roll >= -135.0f) {
//        head_position = POS_LATERAL_IZQ;
//    } else {
//        head_position = POS_PRONO;
//    }
//
//    ultima_posicion = head_position;
//    printf("Pitch: %.1f | Roll: %.1f | Pos: %d\r\n", pitch, roll, head_position);
//
//    return head_position;
//}

HeadPosition_t CalculaPosicion(SPI_HandleTypeDef* Spi, GPIO_TypeDef* CS_Port, uint16_t CS_Pin) {
    static float acc_x_filt = 0.0f, acc_y_filt = 0.0f, acc_z_filt = 0.0f;
    static HeadPosition_t ultima_posicion = POS_DESCONOCIDA;

    uint8_t read_cmd = REG_OUT_X_L | SPI_READ | SPI_AUTO_INC;
    uint8_t tx_buf[7] = { read_cmd, 0, 0, 0, 0, 0, 0 };
    uint8_t rx_buf[7] = { 0 };

    // 1. Asegurar CS alto
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

    // 2. Transmisión SPI rápida con timeout mínimo de 2 ms
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
    HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(Spi, tx_buf, rx_buf, 7, 2);
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

    // 3. Manejo de error SPI sin congelamiento
    if (status != HAL_OK) {
        __HAL_SPI_CLEAR_OVRFLAG(Spi);
        __HAL_SPI_CLEAR_FREFLAG(Spi);
        Spi->State = HAL_SPI_STATE_READY;
        Spi->ErrorCode = HAL_SPI_ERROR_NONE;
        return ultima_posicion;
    }

    // 4. Recomposición de datos de aceleración
    int16_t x_raw = ((int16_t)((rx_buf[2] << 8) | rx_buf[1])) >> 4;
    int16_t y_raw = ((int16_t)((rx_buf[4] << 8) | rx_buf[3])) >> 4;
    int16_t z_raw = ((int16_t)((rx_buf[6] << 8) | rx_buf[5])) >> 4;

    float acc_x = (float)x_raw / LA_SENSITIVITY_2G;
    float acc_y = (float)y_raw / LA_SENSITIVITY_2G;
    float acc_z = (float)z_raw / LA_SENSITIVITY_2G;

    // 5. Filtro IIR
    acc_x_filt = (ALPHA * acc_x) + ((1.0f - ALPHA) * acc_x_filt);
    acc_y_filt = (ALPHA * acc_y) + ((1.0f - ALPHA) * acc_y_filt);
    acc_z_filt = (ALPHA * acc_z) + ((1.0f - ALPHA) * acc_z_filt);

    // 6. Cálculo de ángulos (Inclinación Pitch y Roll)
    // Se usa la aproximación directa de planos para evitar el sqrtf() en tiempo de ejecución
    pitch = atan2f(acc_x_filt, acc_z_filt) * (180.0f / (float)M_PI);
    roll  = atan2f(acc_y_filt, acc_z_filt) * (180.0f / (float)M_PI);

    // 7. Evaluación de Postura
    HeadPosition_t head_position = POS_DESCONOCIDA;
    if (pitch > 45.0f || pitch < -45.0f) {
        head_position = POS_ERGUIDO;
    } else if (roll > -45.0f && roll < 45.0f) {
        head_position = POS_SUPINO;
    } else if (roll >= 45.0f && roll < 135.0f) {
        head_position = POS_LATERAL_DER;
    } else if (roll <= -45.0f && roll >= -135.0f) {
        head_position = POS_LATERAL_IZQ;
    } else {
        head_position = POS_PRONO;
    }

    ultima_posicion = head_position;

    // NOTA: Se comenta el printf para no saturar los ciclos de CPU en el secuenciador.
    // Si se requiere depuración, habilitar solo para pruebas puntuales:
    // printf("P:%d | R:%d | Pos:%d\r\n", (int)pitch, (int)roll, head_position);

    return head_position;
}
#endif


#if !_IIS328DQ_
bool TestAcelerometer(SPI_HandleTypeDef* Spi, GPIO_TypeDef* CS_Port, uint16_t CS_Pin) {
    uint8_t txData[2] = {0x80 | 0x00, 0x00}; // Lectura WHO_AM_I (0x00)
    uint8_t rx_buf[2] = {0};

    // 1. Leer WHO_AM_I
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
    HAL_SPI_TransmitReceive(Spi, txData, rx_buf, 2, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);



    // Impresión de depuración (el ID real está en el índice 1)
    printf("WHO_AM_I rx[0]:0x%02X | rx[1]:0x%02X \r\n", rx_buf[0], rx_buf[1]);

    // Retornar true si el dispositivo respondió correctamente con ID 0xE5
    return (rx_buf[1] == 0xE5);
}

void InicializacionAcelerometro(SPI_HandleTypeDef* Spi, GPIO_TypeDef* CS_Port, uint16_t CS_Pin) {

	    uint8_t PowerCtl_w[2] = {0x2D, 0x08};   // Escritura POWER_CTL -> 0x08 (Measure)
	    uint8_t DataFormat_w[2] = {0x31, 0x0B}; // Escritura DATA_FORMAT -> 0x0B (+/-16g Full Res)
	    uint8_t PowerCtl_r[2] = {0x80 |0x2D, 0x00};   // Escritura POWER_CTL -> 0x08 (Measure)
	    uint8_t PowerCtl_rx[2] = {0x00};   // Escritura POWER_CTL -> 0x08 (Measure
	    uint8_t DataFormat_r[2] = {0x80 |0x31, 0x00};
	    uint8_t DataFormat_rx[2] = {0x00};


	      HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
	      HAL_SPI_Transmit(Spi, PowerCtl_w, 2, HAL_MAX_DELAY);
	      HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

	      HAL_Delay(10);

	      // 3. Escribir DATA_FORMAT
	      HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
	      HAL_SPI_Transmit(Spi, DataFormat_w, 2, HAL_MAX_DELAY);
	      HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

	      HAL_Delay(10);

	      HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
	      HAL_SPI_TransmitReceive(Spi, PowerCtl_r, PowerCtl_rx, 2, HAL_MAX_DELAY);
	      HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

	          HAL_Delay(10);

	       HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
	       HAL_SPI_TransmitReceive(Spi, DataFormat_r, DataFormat_rx, 2, HAL_MAX_DELAY);
	       HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

	       printf("PowerCtl_r: %X-%X |DataFormat_r: %x-%x \r\n",PowerCtl_rx[0],PowerCtl_rx[1],DataFormat_rx[0],DataFormat_rx[1]);

	}




HeadPosition_t CalculaPosicion(SPI_HandleTypeDef* Spi, GPIO_TypeDef* CS_Port, uint16_t CS_Pin) {
    static float acc_x_filt = 0.0f, acc_y_filt = 0.0f, acc_z_filt = 0.0f;
    static HeadPosition_t ultima_posicion = POS_DESCONOCIDA;

    // Comando ADXL345: 0x32 (DATAX0) | 0x80 (Read) | 0x40 (MB) = 0xF2
    uint8_t read_cmd = 0xF2;
    uint8_t tx_buf[7] = { read_cmd, 0, 0, 0, 0, 0, 0 };
    uint8_t rx_buf[7] = { 0 };

    // 1. Asegurar estado alto en CS por si quedó flotando/bajo por ruido
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

    // 2. Transmisión SPI con detección de errores
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_RESET);
    HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(Spi, tx_buf, rx_buf, 7, 50);
    HAL_GPIO_WritePin(CS_Port, CS_Pin, GPIO_PIN_SET);

    // 3. Recuperación si ocurre un error en el bus SPI
    if (status != HAL_OK) {
        __HAL_SPI_CLEAR_OVRFLAG(Spi);
        __HAL_SPI_CLEAR_FREFLAG(Spi);
        Spi->State = HAL_SPI_STATE_READY;
        Spi->ErrorCode = HAL_SPI_ERROR_NONE;

        return ultima_posicion;
    }

    // 4. Recomposición de datos RAW (Sin desplazamiento >> 4)
    int16_t x_raw = (int16_t)((rx_buf[2] << 8) | rx_buf[1]);
    int16_t y_raw = (int16_t)((rx_buf[4] << 8) | rx_buf[3]);
    int16_t z_raw = (int16_t)((rx_buf[6] << 8) | rx_buf[5]);

    // 5. Conversión a unidades de Gravedad (g)
    float acc_x = (float)x_raw * ADXL345_SENSITIVITY_FULL_RES;
    float acc_y = (float)y_raw * ADXL345_SENSITIVITY_FULL_RES;
    float acc_z = (float)z_raw * ADXL345_SENSITIVITY_FULL_RES;

    // Filtro IIR
    acc_x_filt = (ALPHA * acc_x) + ((1.0f - ALPHA) * acc_x_filt);
    acc_y_filt = (ALPHA * acc_y) + ((1.0f - ALPHA) * acc_y_filt);
    acc_z_filt = (ALPHA * acc_z) + ((1.0f - ALPHA) * acc_z_filt);

    // Ángulos Pitch y Roll
    pitch = atan2f(acc_x_filt, sqrtf(acc_y_filt * acc_y_filt + acc_z_filt * acc_z_filt)) * (180.0f / M_PI);
    roll  = atan2f(acc_y_filt, acc_z_filt) * (180.0f / M_PI);

    // Postura
    HeadPosition_t head_position = POS_DESCONOCIDA;
    if (pitch > 45.0f || pitch < -45.0f) {
        head_position = POS_ERGUIDO;
    } else if (roll > -45.0f && roll < 45.0f) {
        head_position = POS_SUPINO;
    } else if (roll >= 45.0f && roll < 135.0f) {
        head_position = POS_LATERAL_DER;
    } else if (roll <= -45.0f && roll >= -135.0f) {
        head_position = POS_LATERAL_IZQ;
    } else {
        head_position = POS_PRONO;
    }

    ultima_posicion = head_position;
    printf("Pitch: %.1f | Roll: %.1f | Pos: %d\r\n", pitch, roll, head_position);


    return head_position;
//    HAL_Delay(500);

}
#endif
