/*
 * MAX30102.c
 *
 *  Created on: Sep 28, 2026
 *      Author: thiago
 */

#include "MAX30102.h"
#include "FreeRTOS.h"
#include "task.h"

#define MAX30102_I2C_ADDR				((uint8_t) 0xAE)

/*------------ MAPA DE MEMORIA ------------*/

// INTERRUPT REGISTERS
#define MAX30102_REG_INT_STATUS_1		((uint8_t) 0x00)
#define MAX30102_REG_INT_STATUS_2		((uint8_t) 0x01)
#define MAX30102_REG_INT_ENABLE_1		((uint8_t) 0x02)
#define MAX30102_REG_INT_ENABLE_2		((uint8_t) 0x03)

// FIFO REGISTERS
#define MAX30102_REG_FIFO_WRITE_PTR		((uint8_t) 0x04)
#define MAX30102_REG_FIFO_OVF_CNTR		((uint8_t) 0x05)
#define MAX30102_REG_FIFO_READ_PTR		((uint8_t) 0x06)
#define MAX30102_REG_FIFO_DATA_REG		((uint8_t) 0x07)

// CONFIGURATION REGISTERS
#define MAX30102_REG_FIFO_CONF			((uint8_t) 0x08)
#define MAX30102_REG_MODE_CONF			((uint8_t) 0x09)
#define MAX30102_REG_SpO2_CONF			((uint8_t) 0x0A)
#define MAX30102_REG_LED1_PA			((uint8_t) 0x0C)
#define MAX30102_REG_LED2_PA			((uint8_t) 0x0D)
#define MAX30102_REG_MULTI_LED_CNTL_1	((uint8_t) 0x11)
#define MAX30102_REG_MULTI_LED_CNTL_2	((uint8_t) 0x12)

// DIE TEMPERATURE REGISTERS
#define MAX30102_REG_TEMP_INT			((uint8_t) 0x1F)
#define MAX30102_REG_TEMP_FRAC			((uint8_t) 0x20)
#define MAX30102_REG_TEMP_ENABLE		((uint8_t) 0x21)

// PART ID REGISTERS
#define MAX30102_REG_REV_ID				((uint8_t) 0xFE)
#define MAX30102_REG_PART_ID			((uint8_t) 0xFF)

/*------------ Macros para uso interno ------------*/
#define MAX30102_INT_A_FULL_MASK		((uint8_t) 0x80)
#define MAX30102_INT_PPG_RDY_MASK		((uint8_t) 0x40)
#define MAX30102_INT_ALC_OVF_MASK		((uint8_t) 0x20)
#define MAX30102_INT_PWR_RDY_MASK		((uint8_t) 0x01)
#define MAX30102_INT_TEMP_RDY_MASK		((uint8_t) 0x02)

// FIFO MASKS
#define MAX30102_FIFO_WRITE_PTR_MASK	((uint8_t) 0x1F)
#define MAX30102_FIFO_OVF_CNTR_MASK		((uint8_t) 0x1F)
#define MAX30102_FIFO_READ_PTR_MASK		((uint8_t) 0x1F)

// FIFO CONFIGURATION MASKS
#define MAX30102_FIFO_CONF_SMP_AVE_MASK		((uint8_t) 0xE0)
#define MAX30102_FIFO_CONF_ROLL_OVER_MASK	((uint8_t) 0x10)
#define MAX30102_FIFO_CONF_A_FULL_MASK		((uint8_t) 0x0F)

// MODE CONFIGURATION MASKS
#define MAX30102_MODE_CONF_SHDN_MASK	((uint8_t) 0x80)
#define MAX30102_MODE_CONF_RESET_MASK	((uint8_t) 0x40)
#define MAX30102_MODE_CONF_RESET		((uint8_t) 0x40)

// MULTI LED MODE CONTROL MASKS
#define MAX30102_MULTI_LED_SLOT_13_MASK	((uint8_t) 0x07)
#define MAX30102_MULTI_LED_SLOT_24_MASK	((uint8_t) 0x70)

// TEMPERATURE FRACTION MASK
#define MAX30102_TEMP_FRAC_MASK			((uint8_t) 0x0F)

// OTHER DEFINES
#define MAX30102_NO_MASK				((uint8_t) 0xFF)
#define MAX30102_18_BIT_MASK			((uint32_t) 0x0003FFFF)

/*-------------------- Funciones de uso interno --------------------*/
static MAX30102_Status_t MAX30102_Register_Write(I2C_HandleTypeDef *hi2c, uint8_t Reg_Addr, uint8_t Reg_Set_Value);
static Register_Read_Status_t MAX30102_Register_Status(I2C_HandleTypeDef *hi2c, uint8_t Reg_Addr, uint8_t Reg_Mask);
static MAX30102_Status_t MAX30102_Connect(I2C_HandleTypeDef *hi2c);

static MAX30102_Status_t MAX30102_Register_Write(I2C_HandleTypeDef *hi2c, uint8_t Reg_Addr, uint8_t Reg_Set_Value)
{
	uint8_t value = Reg_Set_Value;
	if (HAL_I2C_Mem_Write(hi2c, MAX30102_I2C_ADDR, Reg_Addr, I2C_MEMADD_SIZE_8BIT, &value, 1, MAX30102_I2C_TIMEOUT) != HAL_OK)
		return MAX30102_ERR_I2C;

	return MAX30102_OK;
}

static Register_Read_Status_t MAX30102_Register_Status(I2C_HandleTypeDef *hi2c, uint8_t Reg_Addr, uint8_t Reg_Mask)
{
	Register_Read_Status_t lectura;
	lectura.dato = 0;

	if (HAL_I2C_Mem_Read(hi2c, MAX30102_I2C_ADDR, Reg_Addr, I2C_MEMADD_SIZE_8BIT, &(lectura.dato), 1, MAX30102_I2C_TIMEOUT) == HAL_OK)
	{
		lectura.estado = MAX30102_OK;
		lectura.dato &= Reg_Mask;
	}
	else
	{
		lectura.estado = MAX30102_ERR_I2C;
		lectura.dato = 0;
	}

	return lectura;
}

static MAX30102_Status_t MAX30102_Connect(I2C_HandleTypeDef *hi2c)
{
	Register_Read_Status_t lectura = MAX30102_Register_Status(hi2c, MAX30102_REG_PART_ID, MAX30102_NO_MASK);

	if (lectura.estado != MAX30102_OK)
		return MAX30102_ERR_I2C;

	if (lectura.dato != MAX30102_EXPECTED_PART_ID)
		return MAX30102_ERR_ID;

	return MAX30102_OK;
}

/*-------------------- Implementación de funciones públicas --------------------*/

MAX30102_Status_t MAX30102_Clear_FIFO(I2C_HandleTypeDef *hi2c)
{
	if (MAX30102_Fifo_Write_Ptr_Set(hi2c, 0x00) != MAX30102_OK) return MAX30102_ERR_I2C;
	if (MAX30102_Fifo_Ovf_Cntr_Set(hi2c, 0x00) != MAX30102_OK) return MAX30102_ERR_I2C;
	if (MAX30102_Fifo_Read_Ptr_Set(hi2c, 0x00) != MAX30102_OK) return MAX30102_ERR_I2C;

	return MAX30102_OK;
}

MAX30102_Status_t MAX30102_Clear_Interrupts(I2C_HandleTypeDef *hi2c, uint8_t *int1_status, uint8_t *int2_status)
{
	uint8_t status[2] = {0};

	// Leer INT_STATUS_1 y INT_STATUS_2 limpia los flags y libera el pin INT
	if (HAL_I2C_Mem_Read(hi2c, MAX30102_I2C_ADDR, MAX30102_REG_INT_STATUS_1, I2C_MEMADD_SIZE_8BIT, status, 2, MAX30102_I2C_TIMEOUT) != HAL_OK)
		return MAX30102_ERR_I2C;

	if (int1_status != NULL) *int1_status = status[0];
	if (int2_status != NULL) *int2_status = status[1];

	return MAX30102_OK;
}

MAX30102_Status_t MAX30102_Generic_SpO2_Conf(I2C_HandleTypeDef *hi2c)
{
	if (MAX30102_FIFO_Conf(hi2c, MAX30102_FIFO_CONF_SMP_AVE_4, MAX30102_FIFO_CONF_ROLL_OVER_ENABLE, MAX30102_FIFO_CONF_A_FULL_ISSUED(17)) != MAX30102_OK)
		return MAX30102_ERR_CONF;

	if (MAX30102_MODE_Conf(hi2c, MAX30102_MODE_CONF_SpO2) != MAX30102_OK)
		return MAX30102_ERR_CONF;

	if (MAX30102_SpO2_Conf(hi2c, MAX30102_SpO2_CONF_ADC_RANGE_4096, MAX30102_SpO2_CONF_SMP_RATE_100, MAX30102_SpO2_CONF_LED_WIDTH_411) != MAX30102_OK)
		return MAX30102_ERR_CONF;

	if (MAX30102_LED_PA_Conf(hi2c, MAX30102_LED1_PA, 32) != MAX30102_OK) // 32 * 0.2 mA = 6.4 mA
		return MAX30102_ERR_CONF;

	if (MAX30102_LED_PA_Conf(hi2c, MAX30102_LED2_PA, 32) != MAX30102_OK)
		return MAX30102_ERR_CONF;

	return MAX30102_OK;
}

MAX30102_Status_t MAX30102_Generic_HR_Conf(I2C_HandleTypeDef *hi2c)
{
	if (MAX30102_FIFO_Conf(hi2c, MAX30102_FIFO_CONF_SMP_AVE_8, MAX30102_FIFO_CONF_ROLL_OVER_ENABLE, MAX30102_FIFO_CONF_A_FULL_ISSUED(17)) != MAX30102_OK)
		return MAX30102_ERR_CONF;

	if (MAX30102_MODE_Conf(hi2c, MAX30102_MODE_CONF_HEART_RATE) != MAX30102_OK)
		return MAX30102_ERR_CONF;

	if (MAX30102_SpO2_Conf(hi2c, MAX30102_SpO2_CONF_ADC_RANGE_4096, MAX30102_SpO2_CONF_SMP_RATE_100, MAX30102_SpO2_CONF_LED_WIDTH_411) != MAX30102_OK)
		return MAX30102_ERR_CONF;

	if (MAX30102_LED_PA_Conf(hi2c, MAX30102_LED1_PA, 32) != MAX30102_OK) // 6.4 mA
		return MAX30102_ERR_CONF;

	return MAX30102_OK;
}

MAX30102_Status_t MAX30102_Init(I2C_HandleTypeDef *hi2c, uint8_t mode)
{
	MAX30102_Status_t status;

	// 1. Verifica conexión y PART_ID (0x15)
	status = MAX30102_Connect(hi2c);
	if (status != MAX30102_OK)
		return status;

	// 2. Resetea por software el sensor
	if (MAX30102_RESET(hi2c) != MAX30102_OK)
		return MAX30102_ERR_RESET;

	vTaskDelay(pdMS_TO_TICKS(10));

	// 3. Limpia los punteros de la FIFO (requisito del datasheet)
	if (MAX30102_Clear_FIFO(hi2c) != MAX30102_OK)
		return MAX30102_ERR_CONF;

	// 4. Aplica la configuración genérica según el modo elegido
	switch (mode)
	{
		case MAX30102_MODE_CONF_HEART_RATE:
			status = MAX30102_Generic_HR_Conf(hi2c);
			break;

		case MAX30102_MODE_CONF_SpO2:
			status = MAX30102_Generic_SpO2_Conf(hi2c);
			break;

		default:
			return MAX30102_ERR_INVALID_PARAM;
	}

	if (status != MAX30102_OK)
		return status;

	// 5. Deshabilita interrupciones externas (modo polling) y limpia flags
	if (MAX30102_Set_Int_Ena_1_Register(hi2c, MAX30102_INT_A_FULL_DISABLE, MAX30102_INT_PPG_RDY_DISABLE, MAX30102_INT_ALC_OVF_DISABLE) != MAX30102_OK)
		return MAX30102_ERR_CONF;

	return MAX30102_Clear_Interrupts(hi2c, NULL, NULL);
}

MAX30102_Status_t MAX30102_FIFO_Conf(I2C_HandleTypeDef *hi2c, uint8_t smp_avg, uint8_t roll_over_en, uint8_t a_full)
{
	uint8_t fifo_conf = ((smp_avg & MAX30102_FIFO_CONF_SMP_AVE_MASK) |
						 (roll_over_en & MAX30102_FIFO_CONF_ROLL_OVER_MASK) |
						 (a_full & MAX30102_FIFO_CONF_A_FULL_MASK));

	return MAX30102_Register_Write(hi2c, MAX30102_REG_FIFO_CONF, fifo_conf);
}

MAX30102_Status_t MAX30102_MODE_Conf(I2C_HandleTypeDef *hi2c, uint8_t mode)
{
	return MAX30102_Register_Write(hi2c, MAX30102_REG_MODE_CONF, (mode & MAX30102_MODE_CONF_MASK));
}

MAX30102_Status_t MAX30102_RESET(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Write(hi2c, MAX30102_REG_MODE_CONF, MAX30102_MODE_CONF_RESET);
}

MAX30102_Status_t MAX30102_SHUT_DOWN(I2C_HandleTypeDef *hi2c, uint8_t shutdown)
{
	// Read-Modify-Write para preservar el modo operativo configurado en los bits [2:0]
	Register_Read_Status_t reg = MAX30102_Register_Status(hi2c, MAX30102_REG_MODE_CONF, MAX30102_NO_MASK);
	if (reg.estado != MAX30102_OK)
		return reg.estado;

	uint8_t new_val = (reg.dato & ~MAX30102_MODE_CONF_SHDN_MASK) | (shutdown & MAX30102_MODE_CONF_SHDN_MASK);
	return MAX30102_Register_Write(hi2c, MAX30102_REG_MODE_CONF, new_val);
}

MAX30102_Status_t MAX30102_SpO2_Conf(I2C_HandleTypeDef *hi2c, uint8_t adc_range, uint8_t smp_rate, uint8_t pulse_width)
{
	uint8_t spo2_conf = ((adc_range & MAX30102_SpO2_CONF_ADC_RANGE_MASK) |
						 (smp_rate & MAX30102_SpO2_CONF_SMP_RATE_MASK) |
						 (pulse_width & MAX30102_SpO2_CONF_LED_WIDTH_MASK));

	return MAX30102_Register_Write(hi2c, MAX30102_REG_SpO2_CONF, spo2_conf);
}

MAX30102_Status_t MAX30102_LED_PA_Conf(I2C_HandleTypeDef *hi2c, uint8_t LED, uint8_t mA_x5)
{
	if (LED == MAX30102_LED1_PA)
		return MAX30102_Register_Write(hi2c, MAX30102_REG_LED1_PA, mA_x5);

	if (LED == MAX30102_LED2_PA)
		return MAX30102_Register_Write(hi2c, MAX30102_REG_LED2_PA, mA_x5);

	return MAX30102_ERR_INVALID_PARAM;
}

MAX30102_Status_t MAX30102_MULTI_LED_Conf(I2C_HandleTypeDef *hi2c, uint8_t *which_led, uint8_t size)
{
	if (which_led == NULL || size == 0 || size > 4)
		return MAX30102_ERR_INVALID_PARAM;

	uint8_t conf[4] = {0};
	for (uint8_t i = 0; i < size; i++)
	{
		conf[i] = which_led[i];
	}

	uint8_t slot1 = (conf[0] & MAX30102_MULTI_LED_SLOT_13_MASK) | ((conf[1] << 4) & MAX30102_MULTI_LED_SLOT_24_MASK);
	if (MAX30102_Register_Write(hi2c, MAX30102_REG_MULTI_LED_CNTL_1, slot1) != MAX30102_OK)
		return MAX30102_ERR_I2C;

	uint8_t slot2 = (conf[2] & MAX30102_MULTI_LED_SLOT_13_MASK) | ((conf[3] << 4) & MAX30102_MULTI_LED_SLOT_24_MASK);
	if (MAX30102_Register_Write(hi2c, MAX30102_REG_MULTI_LED_CNTL_2, slot2) != MAX30102_OK)
		return MAX30102_ERR_I2C;

	return MAX30102_OK;
}

MAX30102_Status_t MAX30102_Set_Int_Ena_1_Register(I2C_HandleTypeDef *hi2c, uint8_t A_Full_Ena, uint8_t Ppg_Rdy_Ena, uint8_t Alc_Ovf_Ena)
{
	uint8_t Int_Ena_1_Register = (A_Full_Ena & MAX30102_INT_A_FULL_MASK) |
								 (Ppg_Rdy_Ena & MAX30102_INT_PPG_RDY_MASK) |
								 (Alc_Ovf_Ena & MAX30102_INT_ALC_OVF_MASK);

	return MAX30102_Register_Write(hi2c, MAX30102_REG_INT_ENABLE_1, Int_Ena_1_Register);
}

MAX30102_Status_t MAX30102_Set_Int_Ena_2_Register(I2C_HandleTypeDef *hi2c, uint8_t Temp_Rdy_Ena)
{
	uint8_t Int_Ena_2_Register = (Temp_Rdy_Ena & MAX30102_INT_TEMP_RDY_MASK);
	return MAX30102_Register_Write(hi2c, MAX30102_REG_INT_ENABLE_2, Int_Ena_2_Register);
}

Register_Read_Status_t MAX30102_Int_A_FULL_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_INT_STATUS_1, MAX30102_INT_A_FULL_MASK);
}

Register_Read_Status_t MAX30102_Int_PPG_RDY_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_INT_STATUS_1, MAX30102_INT_PPG_RDY_MASK);
}

Register_Read_Status_t MAX30102_Int_ALC_OVF_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_INT_STATUS_1, MAX30102_INT_ALC_OVF_MASK);
}

Register_Read_Status_t MAX30102_Int_Pwr_Rdy_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_INT_STATUS_1, MAX30102_INT_PWR_RDY_MASK);
}

Register_Read_Status_t MAX30102_Int_Temp_Rdy_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_INT_STATUS_2, MAX30102_INT_TEMP_RDY_MASK);
}

Register_Read_Status_t MAX30102_Fifo_Write_Ptr_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_FIFO_WRITE_PTR, MAX30102_FIFO_WRITE_PTR_MASK);
}

MAX30102_Status_t MAX30102_Fifo_Write_Ptr_Set(I2C_HandleTypeDef *hi2c, uint8_t value)
{
	return MAX30102_Register_Write(hi2c, MAX30102_REG_FIFO_WRITE_PTR, (value & MAX30102_FIFO_WRITE_PTR_MASK));
}

Register_Read_Status_t MAX30102_Fifo_Ovf_Cntr_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_FIFO_OVF_CNTR, MAX30102_FIFO_OVF_CNTR_MASK);
}

MAX30102_Status_t MAX30102_Fifo_Ovf_Cntr_Set(I2C_HandleTypeDef *hi2c, uint8_t value)
{
	return MAX30102_Register_Write(hi2c, MAX30102_REG_FIFO_OVF_CNTR, (value & MAX30102_FIFO_OVF_CNTR_MASK));
}

Register_Read_Status_t MAX30102_Fifo_Read_Ptr_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_FIFO_READ_PTR, MAX30102_FIFO_READ_PTR_MASK);
}

MAX30102_Status_t MAX30102_Fifo_Read_Ptr_Set(I2C_HandleTypeDef *hi2c, uint8_t value)
{
	return MAX30102_Register_Write(hi2c, MAX30102_REG_FIFO_READ_PTR, (value & MAX30102_FIFO_READ_PTR_MASK));
}

Register_Read_Status_t MAX30102_Temp_Int_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_TEMP_INT, MAX30102_NO_MASK);
}

Register_Read_Status_t MAX30102_Temp_Frac_Status(I2C_HandleTypeDef *hi2c)
{
	return MAX30102_Register_Status(hi2c, MAX30102_REG_TEMP_FRAC, MAX30102_TEMP_FRAC_MASK);
}

MAX30102_Status_t MAX30102_Set_Temp_Enable(I2C_HandleTypeDef *hi2c, uint8_t Temp_Ena)
{
	return MAX30102_Register_Write(hi2c, MAX30102_REG_TEMP_ENABLE, (Temp_Ena & MAX30102_TEMP_CONF_MASK));
}

MAX30102_Status_t MAX30102_Read_SpO2_Sample(I2C_HandleTypeDef *hi2c, uint32_t *red_led, uint32_t *i_red_led)
{
	if (red_led == NULL || i_red_led == NULL)
		return MAX30102_ERR_INVALID_PARAM;

	uint8_t buffer[6];

	if (HAL_I2C_Mem_Read(hi2c, MAX30102_I2C_ADDR, MAX30102_REG_FIFO_DATA_REG, I2C_MEMADD_SIZE_8BIT, buffer, 6, MAX30102_I2C_TIMEOUT) != HAL_OK)
		return MAX30102_ERR_I2C;

	*red_led = (((uint32_t)buffer[0] << 16) | ((uint32_t)buffer[1] << 8) | (uint32_t)buffer[2]) & MAX30102_18_BIT_MASK;
	*i_red_led = (((uint32_t)buffer[3] << 16) | ((uint32_t)buffer[4] << 8) | (uint32_t)buffer[5]) & MAX30102_18_BIT_MASK;

	return MAX30102_OK;
}

MAX30102_Status_t MAX30102_Read_SpO2_FIFO(I2C_HandleTypeDef *hi2c, uint32_t *red_buffer, uint32_t *ir_buffer, uint8_t max_samples, uint8_t *samples_read)
{
	if (red_buffer == NULL || ir_buffer == NULL || samples_read == NULL || max_samples == 0)
		return MAX30102_ERR_INVALID_PARAM;

	*samples_read = 0;

	// Leer punteros WR, OVF y RD en una sola ráfaga de 3 bytes (registros 0x04, 0x05, 0x06)
	uint8_t ptrs[3] = {0};
	if (HAL_I2C_Mem_Read(hi2c, MAX30102_I2C_ADDR, MAX30102_REG_FIFO_WRITE_PTR, I2C_MEMADD_SIZE_8BIT, ptrs, 3, MAX30102_I2C_TIMEOUT) != HAL_OK)
		return MAX30102_ERR_I2C;

	uint8_t wr_ptr = ptrs[0] & MAX30102_FIFO_WRITE_PTR_MASK;
	uint8_t ovf_cntr = ptrs[1] & MAX30102_FIFO_OVF_CNTR_MASK;
	uint8_t rd_ptr = ptrs[2] & MAX30102_FIFO_READ_PTR_MASK;

	uint8_t available = 0;
	if (ovf_cntr > 0)
	{
		available = MAX30102_FIFO_DEPTH;
	}
	else
	{
		available = (wr_ptr - rd_ptr) & 0x1F;
	}

	if (available == 0)
		return MAX30102_OK;

	if (available > max_samples)
		available = max_samples;

	// Buffer máximo para 32 muestras * 6 bytes = 192 bytes
	uint8_t raw_data[MAX30102_FIFO_DEPTH * 6];
	uint16_t bytes_to_read = available * 6;

	if (HAL_I2C_Mem_Read(hi2c, MAX30102_I2C_ADDR, MAX30102_REG_FIFO_DATA_REG, I2C_MEMADD_SIZE_8BIT, raw_data, bytes_to_read, MAX30102_I2C_TIMEOUT) != HAL_OK)
		return MAX30102_ERR_I2C;

	for (uint8_t i = 0; i < available; i++)
	{
		uint16_t idx = i * 6;
		red_buffer[i] = (((uint32_t)raw_data[idx] << 16) | ((uint32_t)raw_data[idx + 1] << 8) | (uint32_t)raw_data[idx + 2]) & MAX30102_18_BIT_MASK;
		ir_buffer[i]  = (((uint32_t)raw_data[idx + 3] << 16) | ((uint32_t)raw_data[idx + 4] << 8) | (uint32_t)raw_data[idx + 5]) & MAX30102_18_BIT_MASK;
	}

	*samples_read = available;
	return MAX30102_OK;
}

MAX30102_Status_t MAX30102_Read_HR_Sample(I2C_HandleTypeDef *hi2c, uint32_t *red_led)
{
	if (red_led == NULL)
		return MAX30102_ERR_INVALID_PARAM;

	uint8_t buffer[3];

	if (HAL_I2C_Mem_Read(hi2c, MAX30102_I2C_ADDR, MAX30102_REG_FIFO_DATA_REG, I2C_MEMADD_SIZE_8BIT, buffer, 3, MAX30102_I2C_TIMEOUT) != HAL_OK)
		return MAX30102_ERR_I2C;

	*red_led = (((uint32_t)buffer[0] << 16) | ((uint32_t)buffer[1] << 8) | (uint32_t)buffer[2]) & MAX30102_18_BIT_MASK;

	return MAX30102_OK;
}

MAX30102_Status_t MAX30102_Read_Multi_Led_Sample(I2C_HandleTypeDef *hi2c, uint32_t *leds, uint32_t slots)
{
	if (leds == NULL || slots == 0 || slots > 4)
		return MAX30102_ERR_INVALID_PARAM;

	uint32_t size = slots * 3;
	uint8_t buffer[12];

	if (HAL_I2C_Mem_Read(hi2c, MAX30102_I2C_ADDR, MAX30102_REG_FIFO_DATA_REG, I2C_MEMADD_SIZE_8BIT, buffer, size, MAX30102_I2C_TIMEOUT) != HAL_OK)
		return MAX30102_ERR_I2C;

	for (uint32_t i = 0; i < slots; i++)
	{
		leds[i] = (((uint32_t)buffer[i * 3] << 16) | ((uint32_t)buffer[i * 3 + 1] << 8) | (uint32_t)buffer[i * 3 + 2]) & MAX30102_18_BIT_MASK;
	}

	return MAX30102_OK;
}
