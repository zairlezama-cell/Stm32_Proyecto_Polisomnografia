/**
 *************************************************************************************************
 *
 *************************************************************************************************
 */



#include "stm32wbxx_hal.h"
#include "stdbool.h"

//#include "gpio.h"
//#include "main.h"
//#include <stdio.h>
//#include <math.h>

/////***** Actualizar a tu SPI *************///////
//#define SPI1_CS_GPIO_Port GPIOE
//#define SPI1_CS_Pin       GPIO_PIN_12
//////////////////////////////////////////////////////

//////////Registroos/////////////////////////////////////////////////

#define REG_CTRL_REG1    0x20
#define REG_CTRL_REG4    0x23
//REGISTRO DE LECTURAS
#define REG_OUT_X_L      0x28
//BITS DE LECTURA
#define SPI_READ         0x80
//BITS DE AUTOINCREMENTO
#define SPI_AUTO_INC     0x40
//CONVERTIR LOS VALORES EN LOS EJES X,Y,Z A GRAVEDADES UTILIZANDO UN +-2g
//#define LA_SENSITIVITY_2G  16384.0f
#define LA_SENSITIVITY_2G  1024.0f
#define ALPHA              0.08f

typedef enum {
    POS_DESCONOCIDA = 0,
    POS_SUPINO,        // Boca arriba
    POS_PRONO,         // Boca abajo
    POS_LATERAL_IZQ,   // Decúbito lateral izquierdo
    POS_LATERAL_DER,   // Decúbito lateral derecho
    POS_ERGUIDO        // Sentado / Cabeza levantada
} HeadPosition_t;

///////////// Funciones //////////////////
bool TestAcelerometer (SPI_HandleTypeDef* Spi ,GPIO_TypeDef* CS_Port, uint16_t CS_Pin);
void InicializacionAcelerometro(SPI_HandleTypeDef* Spi ,GPIO_TypeDef* CS_Port, uint16_t CS_Pin);
HeadPosition_t CalculaPosicion(SPI_HandleTypeDef* Spi ,GPIO_TypeDef* CS_Port, uint16_t CS_Pin);
