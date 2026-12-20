/*
 * MAX30102.h
 *
 *  Created on: Sep 28, 2026
 *      Author: thiago
 */

#ifndef BSP_MAX30102_MAX30102_H_
#define BSP_MAX30102_MAX30102_H_

#include "main.h"

/*---------- Tipos de retorno y estructuras ----------*/
typedef enum {
	MAX30102_OK = 0,
	MAX30102_ERR_I2C,
	MAX30102_ERR_ID,
	MAX30102_ERR_RESET,
	MAX30102_ERR_CONF,
	MAX30102_ERR_INVALID_PARAM
} MAX30102_Status_t;

typedef struct {
	MAX30102_Status_t estado;
	uint8_t dato;
} Register_Read_Status_t;

/*-------------------- Constantes de Hardware --------------------*/
#define MAX30102_EXPECTED_PART_ID		((uint8_t) 0x15)
#define MAX30102_FIFO_DEPTH				((uint8_t) 32)
#define MAX30102_I2C_TIMEOUT			((uint32_t) 50) // ms

/*-------------------- Macros necesarias para el uso de las funciones --------------------*/
// MODE CONTROL
#define MAX30102_MODE_CONF_MASK			((uint8_t) 0x07)
#define MAX30102_MODE_CONF_HEART_RATE	((uint8_t) 0x02)
#define MAX30102_MODE_CONF_SpO2			((uint8_t) 0x03)
#define MAX30102_MODE_CONF_MULTI_LED	((uint8_t) 0x07)

// SHUTDOWN CONTROL
#define MAX30102_MODE_CONF_SHDN_ENABLE	((uint8_t) 0x80)
#define MAX30102_MODE_CONF_SHDN_DISABLE	((uint8_t) 0x00)

// INTERRUPT COMMANDS
// A_FULL: FIFO Almost Full Flag
#define MAX30102_INT_A_FULL_ENABLE		((uint8_t) 0x80)
#define MAX30102_INT_A_FULL_DISABLE		((uint8_t) 0x00)

// PPG_RDY: New FIFO Data Ready
#define MAX30102_INT_PPG_RDY_ENABLE		((uint8_t) 0x40)
#define MAX30102_INT_PPG_RDY_DISABLE	((uint8_t) 0x00)

// ALC_OVF: Ambient Light Cancellation Overflow
#define MAX30102_INT_ALC_OVF_ENABLE		((uint8_t) 0x20)
#define MAX30102_INT_ALC_OVF_DISABLE	((uint8_t) 0x00)

// DIE_TEMP_RDY: Internal Temperature Ready Flag
#define MAX30102_INT_TEMP_RDY_ENABLE	((uint8_t) 0x02)
#define MAX30102_INT_TEMP_RDY_DISABLE	((uint8_t) 0x00)

// NUMBER OF SAMPLES AVERAGED PER FIFO SAMPLE
#define MAX30102_FIFO_CONF_SMP_NO_AVE	((uint8_t) 0x00)	// No Promedia
#define MAX30102_FIFO_CONF_SMP_AVE_2	((uint8_t) 0x20)	// Hace el promedio con 2 muestras
#define MAX30102_FIFO_CONF_SMP_AVE_4	((uint8_t) 0x40)	// Hace el promedio con 4 muestras
#define MAX30102_FIFO_CONF_SMP_AVE_8	((uint8_t) 0x60)	// Hace el promedio con 8 muestras
#define MAX30102_FIFO_CONF_SMP_AVE_16	((uint8_t) 0x80)	// Hace el promedio con 16 muestras
#define MAX30102_FIFO_CONF_SMP_AVE_32	((uint8_t) 0xA0)	// Hace el promedio con 32 muestras

// FIFO ROLL OVER
#define MAX30102_FIFO_CONF_ROLL_OVER_ENABLE		((uint8_t) 0x10)
#define MAX30102_FIFO_CONF_ROLL_OVER_DISABLE	((uint8_t) 0x00)

// FIFO ALMOST FULL
// Cantidad de muestras sin leer antes de interrumpir (Los valores validos van desde 17 a 32)
static inline uint8_t MAX30102_FIFO_CONF_A_FULL_ISSUED(uint8_t x) {
    if (x < 17) {
        x = 17;
    } else if (x > 32) {
        x = 32;
    }
    return (uint8_t)(32 - x);
}

/*---------- SpO2 CONFIGURATION ----------*/
// SpO2 ADC Range Control (18-Bit Resolution)
#define MAX30102_SpO2_CONF_ADC_RANGE_MASK	((uint8_t) 0x60)
#define MAX30102_SpO2_CONF_ADC_RANGE_2048	((uint8_t) 0x00)	// LSB SIZE: 7.81 pA 	// FULL SCALE: 2048 nA
#define MAX30102_SpO2_CONF_ADC_RANGE_4096	((uint8_t) 0x20)	// LSB SIZE: 15.63 pA 	// FULL SCALE: 4096 nA
#define MAX30102_SpO2_CONF_ADC_RANGE_8192	((uint8_t) 0x40)	// LSB SIZE: 31.25 pA 	// FULL SCALE: 8192 nA
#define MAX30102_SpO2_CONF_ADC_RANGE_16384	((uint8_t) 0x60)	// LSB SIZE: 62.5 pA 	// FULL SCALE: 16384 nA

// SpO2 Sample Rate Control
#define MAX30102_SpO2_CONF_SMP_RATE_MASK	((uint8_t) 0x1C)
#define MAX30102_SpO2_CONF_SMP_RATE_50		((uint8_t) 0x00)	// 50 Samples per second
#define MAX30102_SpO2_CONF_SMP_RATE_100		((uint8_t) 0x04)	// 100 Samples per second
#define MAX30102_SpO2_CONF_SMP_RATE_200		((uint8_t) 0x08)	// 200 Samples per second
#define MAX30102_SpO2_CONF_SMP_RATE_400		((uint8_t) 0x0C)	// 400 Samples per second
#define MAX30102_SpO2_CONF_SMP_RATE_800		((uint8_t) 0x10)	// 800 Samples per second
#define MAX30102_SpO2_CONF_SMP_RATE_1000	((uint8_t) 0x14)	// 1000 Samples per second
#define MAX30102_SpO2_CONF_SMP_RATE_1600	((uint8_t) 0x18)	// 1600 Samples per second
#define MAX30102_SpO2_CONF_SMP_RATE_3200	((uint8_t) 0x1C)	// 3200 Samples per second

// LED Pulse Width Control
#define MAX30102_SpO2_CONF_LED_WIDTH_MASK	((uint8_t) 0x03)
#define MAX30102_SpO2_CONF_LED_WIDTH_69		((uint8_t) 0x00)	// Pulse Width 69 us 	// ADC RESOLUTION: 15 bits
#define MAX30102_SpO2_CONF_LED_WIDTH_118	((uint8_t) 0x01)	// Pulse Width 118 us 	// ADC RESOLUTION: 16 bits
#define MAX30102_SpO2_CONF_LED_WIDTH_215	((uint8_t) 0x02)	// Pulse Width 215 us 	// ADC RESOLUTION: 17 bits
#define MAX30102_SpO2_CONF_LED_WIDTH_411	((uint8_t) 0x03)	// Pulse Width 411 us 	// ADC RESOLUTION: 18 bits

/*---------- LED PULSE AMPLITUDE ----------*/
#define MAX30102_LED1_PA					((uint8_t) 0x00)
#define MAX30102_LED2_PA					((uint8_t) 0x01)

// Helper para convertir mA (0.0 a 51.0 mA) al valor de registro (pasos de 0.2 mA)
static inline uint8_t MAX30102_MA_TO_REG(float mA) {
	if (mA < 0.0f) return 0x00;
	if (mA > 51.0f) return 0xFF;
	return (uint8_t)(mA * 5.0f);
}

/*---------- MULTI LED MODE CONTROL ----------*/
#define MAX30102_MULTI_LED_MODE_CNTL_OFF	((uint8_t) 0x00)	// La ranura de tiempo esta desactivada
#define MAX30102_MULTI_LED_MODE_CNTL_R		((uint8_t) 0x01)	// Se activa el LED rojo
#define MAX30102_MULTI_LED_MODE_CNTL_IR		((uint8_t) 0x02)	// Se activa el LED infra rojo

// DIE TEMPERATURE COMMANDS
#define MAX30102_TEMP_CONF_MASK				((uint8_t) 0x01)
#define MAX30102_TEMP_CONF_ENABLE			((uint8_t) 0x01)
#define MAX30102_TEMP_CONF_DISABLE			((uint8_t) 0x00)

/*-------------------- Funciones pensadas Plug and Play --------------------*/
MAX30102_Status_t MAX30102_Init(I2C_HandleTypeDef *hi2c, uint8_t mode);
MAX30102_Status_t MAX30102_Generic_SpO2_Conf(I2C_HandleTypeDef *hi2c);
MAX30102_Status_t MAX30102_Generic_HR_Conf(I2C_HandleTypeDef *hi2c);
MAX30102_Status_t MAX30102_RESET(I2C_HandleTypeDef *hi2c);
MAX30102_Status_t MAX30102_SHUT_DOWN(I2C_HandleTypeDef *hi2c, uint8_t shutdown);
MAX30102_Status_t MAX30102_Clear_FIFO(I2C_HandleTypeDef *hi2c);
MAX30102_Status_t MAX30102_Clear_Interrupts(I2C_HandleTypeDef *hi2c, uint8_t *int1_status, uint8_t *int2_status);

MAX30102_Status_t MAX30102_Read_HR_Sample(I2C_HandleTypeDef *hi2c, uint32_t *red_led);
MAX30102_Status_t MAX30102_Read_SpO2_Sample(I2C_HandleTypeDef *hi2c, uint32_t *red_led, uint32_t *i_red_led);
MAX30102_Status_t MAX30102_Read_SpO2_FIFO(I2C_HandleTypeDef *hi2c, uint32_t *red_buffer, uint32_t *ir_buffer, uint8_t max_samples, uint8_t *samples_read);
MAX30102_Status_t MAX30102_Read_Multi_Led_Sample(I2C_HandleTypeDef *hi2c, uint32_t *leds, uint32_t slots);

/*-------------------- Funciones pensadas para una configuracion mas personalizada --------------------*/
MAX30102_Status_t MAX30102_FIFO_Conf(I2C_HandleTypeDef *hi2c, uint8_t smp_avg, uint8_t roll_over_en, uint8_t a_full);
MAX30102_Status_t MAX30102_MODE_Conf(I2C_HandleTypeDef *hi2c, uint8_t mode);
MAX30102_Status_t MAX30102_SpO2_Conf(I2C_HandleTypeDef *hi2c, uint8_t adc_range, uint8_t smp_rate, uint8_t pulse_width);
MAX30102_Status_t MAX30102_LED_PA_Conf(I2C_HandleTypeDef *hi2c, uint8_t LED, uint8_t mA_x5);
MAX30102_Status_t MAX30102_MULTI_LED_Conf(I2C_HandleTypeDef *hi2c, uint8_t *which_led, uint8_t size);

MAX30102_Status_t MAX30102_Set_Int_Ena_1_Register(I2C_HandleTypeDef *hi2c, uint8_t A_Full_Ena, uint8_t Ppg_Rdy_Ena, uint8_t Alc_Ovf_Ena);
MAX30102_Status_t MAX30102_Set_Int_Ena_2_Register(I2C_HandleTypeDef *hi2c, uint8_t Temp_Rdy_Ena);

MAX30102_Status_t MAX30102_Fifo_Write_Ptr_Set(I2C_HandleTypeDef *hi2c, uint8_t value);
MAX30102_Status_t MAX30102_Fifo_Ovf_Cntr_Set(I2C_HandleTypeDef *hi2c, uint8_t value);
MAX30102_Status_t MAX30102_Fifo_Read_Ptr_Set(I2C_HandleTypeDef *hi2c, uint8_t value);

/*-------------------- Funciones de lectura --------------------*/
Register_Read_Status_t MAX30102_Int_A_FULL_Status(I2C_HandleTypeDef *hi2c);
Register_Read_Status_t MAX30102_Int_PPG_RDY_Status(I2C_HandleTypeDef *hi2c);
Register_Read_Status_t MAX30102_Int_ALC_OVF_Status(I2C_HandleTypeDef *hi2c);
Register_Read_Status_t MAX30102_Int_Pwr_Rdy_Status(I2C_HandleTypeDef *hi2c);
Register_Read_Status_t MAX30102_Int_Temp_Rdy_Status(I2C_HandleTypeDef *hi2c);
Register_Read_Status_t MAX30102_Fifo_Write_Ptr_Status(I2C_HandleTypeDef *hi2c);
Register_Read_Status_t MAX30102_Fifo_Ovf_Cntr_Status(I2C_HandleTypeDef *hi2c);
Register_Read_Status_t MAX30102_Fifo_Read_Ptr_Status(I2C_HandleTypeDef *hi2c);
Register_Read_Status_t MAX30102_Temp_Int_Status(I2C_HandleTypeDef *hi2c);
Register_Read_Status_t MAX30102_Temp_Frac_Status(I2C_HandleTypeDef *hi2c);

#endif /* BSP_MAX30102_MAX30102_H_ */
