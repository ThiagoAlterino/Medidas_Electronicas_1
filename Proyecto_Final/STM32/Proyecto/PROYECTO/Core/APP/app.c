/*
 * app.c
 *
 *  Created on: Dec 13, 2026
 *      Author: thiago
 */

#include "app.h"

#define PRIORIDAD_BAJA	((uint32_t) 1)
#define PRIORIDAD_MEDIA	((uint32_t) 2)
#define PRIORIDAD_ALTA	((uint32_t) 3)

#define STACK_INIT_CTE     	((uint16_t) 4)
#define STACK_MAX30102_CTE 	((uint16_t) 6)
#define STACK_EMG_CTE     	((uint16_t) 8)
#define STACK_DISPLAY_CTE	((uint16_t) 4)

// --- Defines para ILI9341 ---
// Coordenadas del marco pincipal
#define MARCO_X	((uint32_t) 225)
#define MARCO_CABECERA_Y 	((uint32_t) 28)
#define MARCO_HR_Y			((uint32_t) 125)
#define MARCO_Ox_Y			((uint32_t) 215)
#define MARCO_SENALES_Y		((uint32_t) 134)

// --- Coordenadas del marco de la señal temporal ---

#define TIME_EJE_X_MIN		((uint32_t) 2)
#define TIME_EJE_X_MAX 		((uint32_t) 221)
#define TIME_EJE_Y_MIN		((uint32_t) 39)
#define TIME_EJE_Y_MAX		((uint32_t) 128)
#define TIME_MARCO_ALTURA	((uint32_t) 95)

// --- Coordenadas del marco de la señal en frecuencia ---
#define FFT_EJE_X_MIN		((uint32_t) 2)
#define FFT_EJE_X_MAX 		((uint32_t) 221)
#define FFT_EJE_Y_MIN		((uint32_t) 147)
#define FFT_EJE_Y_MAX		((uint32_t) 231)
#define FFT_MARCO_ALTURA	((uint32_t) 85)

// --- MACROS para ILI9341 ---
#define TIME_X_SCALE(i)  (TIME_EJE_X_MIN + (((i) * (TIME_EJE_X_MAX - TIME_EJE_X_MIN)) / (MUESTRAS_EMG - 1)))
#define TIME_Y_SCALE(v)  (TIME_EJE_Y_MAX - (((v) * (TIME_EJE_Y_MAX - TIME_EJE_Y_MIN)) / DAC_12B))

// --- Defines para MAX30102 ---
#define MAX_SAMPLES		((uint8_t) 32)
#define PPG_FS_HZ		((uint8_t) 25) // Frecuencia en la que toma los datos el sensor

#define PPG_FIR_TAPS 	((uint8_t) 101)
#define PPG_BLOCK_SIZE 	((uint32_t) 1)
#define WINDOW_SIZE		((uint32_t) 50)

// Histeresis de umbral
#define IR_FINGER_ON		((uint32_t) 50000)
#define IR_FINGER_OFF		((uint32_t) 35000)
#define FINGER_OFF_TIMEOUT	((uint32_t) 15)

typedef struct {
    uint8_t bpm;            // Frecuencia cardíaca redondeada al entero más cercano
    uint8_t spo2;           // Saturación de oxígeno redondeada (%)
} Datos_MAX;

// --- Defines para el ADC (muestreo señal EMG)
#define MUESTRAS_EMG	((uint32_t) 128)
#define	DAC_12B			((uint32_t) 4095)	// DAC de 12 bits 4095 puntos

#define EMG_UMBRAL_REPOSO ((float32_t) 30.0)

typedef enum {
	REPOSO = 0,
	NORMAL,
	MODERADA,
	ALTA
} FATIGA_t;

typedef struct {
    uint16_t  senal_temp[MUESTRAS_EMG];    // 128 muestras en el tiempo
    float32_t fft_mag[MUESTRAS_EMG / 2];   // 64 magnitudes de la FFT
    float32_t max_mag;                     // Pico máximo para normalizar
    FATIGA_t  estado_fatiga;               // 0 = Normal, 1 = Moderada, 2 = Alta
} Datos_EMG;

// Defines para el Filtro notch
#define NOTCH_IIR_TAPS 		((uint8_t) 5)

// --- Defines para detección de fatiga EMG ---
#define EMG_FS_HZ               ((float32_t) 1000.0f)
#define EMG_BIN_HZ              ((float32_t) (EMG_FS_HZ / (float32_t)MUESTRAS_EMG)) // 7.8125 Hz
#define EMG_BIN_MIN             ((uint32_t) 3)      // ~23.4 Hz (evita deriva de baja frecuencia)
#define EMG_BIN_MAX             ((uint32_t) 58)     // ~453.1 Hz (límite superior EMG)

#define EMG_VENTANAS_CALIB      ((uint32_t) 16)     // ~2.0 s para fijar f_med_base
#define EMG_VENTANAS_RESET      ((uint32_t) 25)     // ~3.2 s de reposo para reiniciar referencia

// Declaracion de las tareas
static void vTaskInit(void *pvParameters);
static void vTaskMAX30102(void *pvParameters);
static void vTaskEMG(void *pvParameters);
static void vTaskDisplay(void *pvParameters);

// Declaracion de funciones
void Ploteo_Senal_Temp(Datos_EMG *values_ADC);
void Calculo_FFT(uint16_t *vector_senal, float32_t *fft_mag, float32_t *max_mag);
void Calculo_Fatiga(Datos_EMG *valores_ADC);
void Ploteo_FFT(float32_t max_mag,float32_t *fft_mag, ili9341_color_t color_trazo);
void Actualizar_MAX30102(uint8_t BPM ,uint8_t SpO2);
void UI_Dibujar_Marco(void);

QueueHandle_t Valores_MAX30102, Valores_ADC, Cola_ADC_ISR;

ili9341_t *lcd;
arm_rfft_fast_instance_f32 fft_handler;

// Declaraciones para el Filtro pasabanda
arm_fir_instance_f32 S_fir_red;
arm_fir_instance_f32 S_fir_ir;
float32_t fir_state_red[PPG_FIR_TAPS + PPG_BLOCK_SIZE - 1];
float32_t fir_state_ir[PPG_FIR_TAPS + PPG_BLOCK_SIZE - 1];
const float32_t fir_ppg_coeffs[PPG_FIR_TAPS] = {
     -0.000483f,  -0.000827f,  -0.001003f,  -0.000887f,  -0.000478f,
      0.000077f,   0.000517f,   0.000589f,   0.000205f,  -0.000448f,
     -0.000935f,  -0.000775f,   0.000268f,   0.001960f,   0.003610f,
      0.004390f,   0.003828f,   0.002195f,   0.000510f,   0.000065f,
      0.001661f,   0.004976f,   0.008502f,   0.010204f,   0.008655f,
      0.004030f,  -0.001693f,  -0.005584f,  -0.005380f,  -0.000991f,
      0.005006f,   0.008405f,   0.005579f,  -0.004233f,  -0.017907f,
     -0.029520f,  -0.033291f,  -0.026992f,  -0.013972f,  -0.002356f,
     -0.001360f,  -0.016223f,  -0.044265f,  -0.074336f,  -0.090534f,
     -0.078948f,  -0.034560f,   0.034985f,   0.110841f,   0.169437f,
      0.191448f,   0.169437f,   0.110841f,   0.034985f,  -0.034560f,
     -0.078948f,  -0.090534f,  -0.074336f,  -0.044265f,  -0.016223f,
     -0.001360f,  -0.002356f,  -0.013972f,  -0.026992f,  -0.033291f,
     -0.029520f,  -0.017907f,  -0.004233f,   0.005579f,   0.008405f,
      0.005006f,  -0.000991f,  -0.005380f,  -0.005584f,  -0.001693f,
      0.004030f,   0.008655f,   0.010204f,   0.008502f,   0.004976f,
      0.001661f,   0.000065f,   0.000510f,   0.002195f,   0.003828f,
      0.004390f,   0.003610f,   0.001960f,   0.000268f,  -0.000775f,
     -0.000935f,  -0.000448f,   0.000205f,   0.000589f,   0.000517f,
      0.000077f,  -0.000478f,  -0.000887f,  -0.001003f,  -0.000827f,
     -0.000483f
};

// Declaraciones para el Filtro notch
arm_biquad_casd_df1_inst_f32 S_iir_notch;
float32_t notch_state[4] = {0};
const float32_t irr_notch_coeffs[NOTCH_IIR_TAPS] = {
		0.98453371f,  // b0
		-1.87269440f,  // b1
		0.98453371f,  // b2
		1.87269440f,  // -a1
		-0.96906742f   // -a2
};

void app_init(void)
{

	Valores_MAX30102 = xQueueCreate(1, sizeof(Datos_MAX));
	Valores_ADC = xQueueCreate(1, sizeof(Datos_EMG));
	Cola_ADC_ISR  = xQueueCreate(1, sizeof(uint32_t));

	xTaskCreate(vTaskInit, "Tarea encargada de la inicializacion", configMINIMAL_STACK_SIZE * STACK_INIT_CTE, NULL, tskIDLE_PRIORITY + PRIORIDAD_ALTA, NULL);
}

void vTaskInit (void *pvParameters)
{
	// Inicializacion del display ILI9341
	lcd = ili9341_new(
	      &hspi2,
		  D_RESET_GPIO_Port, D_RESET_Pin,
		  D_CS_GPIO_Port,    D_CS_Pin,
		  D_DC_RS_GPIO_Port, D_DC_RS_Pin,
	      isoLandscape
	  );

	UI_Dibujar_Marco();

	arm_rfft_fast_init_f32(&fft_handler, MUESTRAS_EMG);

	// Inicializacion del sensor MAX30102

	MAX30102_Init(&hi2c1, MAX30102_MODE_CONF_SpO2);
	MAX30102_Clear_FIFO(&hi2c1);

	arm_fir_init_f32(&S_fir_red, PPG_FIR_TAPS, (float32_t *)fir_ppg_coeffs, fir_state_red, 1);
	arm_fir_init_f32(&S_fir_ir, PPG_FIR_TAPS, (float32_t *)fir_ppg_coeffs, fir_state_ir, 1);

	arm_biquad_cascade_df1_init_f32(&S_iir_notch, 1, (float32_t *)irr_notch_coeffs, notch_state);

	xTaskCreate(vTaskMAX30102, "Tarea que se encarga del sensor MAX30102", configMINIMAL_STACK_SIZE * STACK_MAX30102_CTE, NULL, tskIDLE_PRIORITY + PRIORIDAD_ALTA, NULL);
	xTaskCreate(vTaskEMG, "Tarea que se encarga de medir la señal EMG", configMINIMAL_STACK_SIZE * STACK_EMG_CTE, NULL, tskIDLE_PRIORITY + PRIORIDAD_MEDIA, NULL);
	xTaskCreate(vTaskDisplay, "Tarea que se encarga del display", configMINIMAL_STACK_SIZE * STACK_DISPLAY_CTE, NULL, tskIDLE_PRIORITY + PRIORIDAD_BAJA, NULL);

	vTaskDelete(NULL);
}

void vTaskMAX30102(void *pvParameters)
{
	Datos_MAX valores;
	volatile float32_t BPM = 0.0f, SpO2 = 0.0f, R = 0.0f;
	uint32_t red_buff[32];
	uint32_t ir_buff[32];
	uint8_t muestras_leidas;
	MAX30102_Status_t sensor_status = MAX30102_ERR_I2C;

	float32_t in_red, ac_red, dc_red;
	float32_t in_ir, ac_ir, dc_ir;

	// Buffer circular DC
	uint32_t dc_buff_red[WINDOW_SIZE] = {0};
	uint32_t dc_buff_ir	[WINDOW_SIZE] = {0};
	uint32_t sum_dc_red = 0, sum_dc_ir = 0;
	uint32_t dc_idx = 0;

	// Deteccion de picos para BPM
	float32_t ac_ir_prev2 = 0.0f, ac_ir_prev1 = 0.0f;
	uint32_t muestras_desde_pico = 0;

	// Acumulador de RMS para el calculo de SpO2
	float32_t sum_sq_red = 0.0f, sum_sq_ir = 0.0f;
	uint32_t win_count = 0;

	// Histeresis de umbral
	volatile uint32_t dedo_detectado = 0;
	uint32_t sin_dedo_count = 0, muestras_dedo_ok = 0;

	while(1)
	{
		sensor_status = MAX30102_Read_SpO2_FIFO(&hi2c1, red_buff, ir_buff, 32, &muestras_leidas);

		if (sensor_status == MAX30102_OK && muestras_leidas > 0)
		{
			for (uint8_t i = 0; i < muestras_leidas; i++)
			{
				if (dedo_detectado == 0)
				{
					// Estado SIN DEDO: se espera que se apoye firme (> 50000)
					if (ir_buff[i] > IR_FINGER_ON)
					{
						dedo_detectado = 1;
						sin_dedo_count = 0;
					}
				}
				else
				{
					// Estado CON DEDO: se tolera micro-movimientos hasta 35000 durante 600 ms
					if (ir_buff[i] < IR_FINGER_OFF)
					{
						sin_dedo_count++;
						if (sin_dedo_count >= FINGER_OFF_TIMEOUT)
						{
							// El dedo fue efectivamente retirado, se lipian todos los valores
							dedo_detectado = 0;
							sin_dedo_count = 0;
							muestras_dedo_ok = 0;

							BPM = 0.0f;
							R = 0.0f;
							SpO2 = 0.0f;

							// Reinicio del historial del filtro FIR
							memset(fir_state_red, 0, sizeof(fir_state_red));
							memset(fir_state_ir,  0, sizeof(fir_state_ir));

							// Reinicio del buffer DC
							memset(dc_buff_red,   0, sizeof(dc_buff_red));
							memset(dc_buff_ir,    0, sizeof(dc_buff_ir));
							sum_dc_red = 0;
							sum_dc_ir  = 0;
							dc_idx     = 0;
							dc_red     = 0.0f;
							dc_ir      = 0.0f;

							// Reinicio de las variables para detectar los picos y calculo de la ventana RMS
							ac_ir_prev1 = 0.0f;
							ac_ir_prev2 = 0.0f;
							muestras_desde_pico = 0;
							sum_sq_red = 0.0f;
							sum_sq_ir  = 0.0f;
							win_count  = 0;
						}
					}
					else
					{
						// El dedo esta apoyado
						sin_dedo_count = 0;

						// --- Paso el dato leido por en sensor al filtro FIR para obtener la componente AC de la señal ---
						in_red = (float32_t) red_buff[i];
						in_ir = (float32_t) ir_buff[i];

						arm_fir_f32(&S_fir_red, &in_red, &ac_red, 1);
						arm_fir_f32(&S_fir_ir, &in_ir, &ac_ir, 1);

						// --- Calculo la componente DC de la señal ---

						sum_dc_red -= dc_buff_red[dc_idx];
						sum_dc_ir -= dc_buff_ir[dc_idx];

						dc_buff_red[dc_idx] = red_buff[i];
						dc_buff_ir[dc_idx] = ir_buff[i];

						sum_dc_red += dc_buff_red[dc_idx];
						sum_dc_ir += dc_buff_ir[dc_idx];

						dc_red = ((float32_t) sum_dc_red) / (50.0f);
						dc_ir = ((float32_t) sum_dc_ir) / (50.0f);

						dc_idx = (dc_idx + 1) % WINDOW_SIZE;
						muestras_dedo_ok++;

						// --- Deteccion de picos para BPM ---
						muestras_desde_pico++;

						if(muestras_dedo_ok >= PPG_FIR_TAPS && ac_ir_prev1 > ac_ir_prev2 && ac_ir_prev1 >= ac_ir && ac_ir_prev1 > 150.0f && muestras_desde_pico >= 12)
						{
							float32_t bpm_inst = (60.0f * ((float32_t) PPG_FS_HZ))/((float32_t) muestras_desde_pico);

							if(bpm_inst >= 40.0f && bpm_inst <= 200.0f)
							{
								BPM = (BPM == 0)? bpm_inst : (0.75f * BPM + 0.25f * bpm_inst);
							}
							muestras_desde_pico = 0;
						}
						ac_ir_prev2 = ac_ir_prev1;
						ac_ir_prev1 = ac_ir;

						if(muestras_dedo_ok >= PPG_FIR_TAPS)
						{
							// --- Ventana de 50 muestras para SpO2 ---
							sum_sq_red += ac_red * ac_red;
							sum_sq_ir += ac_ir * ac_ir;
							win_count++;

							if(win_count >= WINDOW_SIZE)
							{
								float32_t ac_rms_red = sqrtf(sum_sq_red/(float32_t)WINDOW_SIZE);
								float32_t ac_rms_ir = sqrtf(sum_sq_ir/(float32_t)WINDOW_SIZE);

								if(ac_rms_ir > 10.0f && dc_red > 0.0f && dc_ir > 0.0f)
								{
									R = (ac_rms_red * dc_ir) / (dc_red * ac_rms_ir);
									float32_t SpO2_inst = (-45.060f * R * R) + (30.354f * R) + 94.845f;

									if(SpO2_inst > 100.0f)	SpO2_inst = 100.0f;
									if(SpO2_inst < 70.0f)	SpO2_inst = 70.0f;

									SpO2 = (SpO2 == 0.0f)? SpO2_inst : (0.7f * SpO2 + 0.3f * SpO2_inst);
								}
								sum_sq_red = 0.0f;
								sum_sq_ir = 0.0f;
								win_count = 0;
							}
						}
					}
				}
			}
		}
		valores.bpm = (uint8_t) (BPM + 0.5f);
		valores.spo2 = (uint8_t) (SpO2 + 0.5f);

		xQueueOverwrite(Valores_MAX30102,&valores);
		vTaskDelay(pdMS_TO_TICKS(40));
	}
}

void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc)
{
	if(hadc->Instance == ADC1)
	{
		BaseType_t xHigherPriorityTaskWoken = pdFALSE;
		uint32_t offset = 0;
		xQueueOverwriteFromISR(Cola_ADC_ISR,&offset,&xHigherPriorityTaskWoken);
		portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
	}
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
	if(hadc->Instance == ADC1)
	{
		BaseType_t xHigherPriorityTaskWoken = pdFALSE;
		uint32_t offset = MUESTRAS_EMG;
		xQueueOverwriteFromISR(Cola_ADC_ISR,&offset,&xHigherPriorityTaskWoken);
		portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
	}
}

void vTaskEMG(void *pvParameters)
{
	static uint16_t adc_dma_buf[2 * MUESTRAS_EMG] = {0};
	float32_t emg_in[MUESTRAS_EMG];
	float32_t emg_out[MUESTRAS_EMG];
	float32_t emg_rms = 0.0f;

	Datos_EMG valores_ADC = {0};

	uint32_t offset = 0;

	float32_t componente_dc = 0.0f;

	// Inicializo el ADC con su Timer que lo controla
	HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_dma_buf, 2 * MUESTRAS_EMG);
	HAL_TIM_Base_Start(&htim2);

	while(1)
	{
		if(xQueueReceive(Cola_ADC_ISR,&offset,portMAX_DELAY) == pdPASS)
		{
			// 1. Paso los valores leidos por el ADC de uint16_t a float32_t
			for(uint32_t i = 0 ; i < MUESTRAS_EMG ; i++)
				emg_in[i] = adc_dma_buf[offset + i];

			// 1.1 Elimino la componente de continua
			componente_dc = 0.0f;

			arm_mean_f32(emg_in, MUESTRAS_EMG, &componente_dc);
			arm_offset_f32(emg_in, -componente_dc, emg_in, MUESTRAS_EMG);

			// 2. Filtro la señal con un notch 50Hz
			arm_biquad_cascade_df1_f32(&S_iir_notch, emg_in, emg_out, MUESTRAS_EMG);
			arm_rms_f32(emg_out, MUESTRAS_EMG, &emg_rms);

			if(emg_rms > EMG_UMBRAL_REPOSO)
			{

				// 3. Reconstruyo los datos uint16_t centrado en DAC_12B/2, acotado entre 0 y 4095
				float32_t muestra = 0.0;
				for(uint32_t i = 0 ; i < MUESTRAS_EMG ; i++)
				{
					muestra = emg_out[i] + ((float32_t)DAC_12B)/(2.0f);
					if(muestra < 0.0f) muestra = 0.0;
					if(muestra > 4095.0f) muestra = 4095.0;
					valores_ADC.senal_temp[i] = (uint16_t) muestra;
				}

				// 4. Calculo FFT
				Calculo_FFT(valores_ADC.senal_temp, valores_ADC.fft_mag, &valores_ADC.max_mag);

				// 5. Algoritmo para determinar la fatiga
				if(valores_ADC.estado_fatiga == REPOSO)
					valores_ADC.estado_fatiga = NORMAL;
				Calculo_Fatiga(&valores_ADC);	// calcula la fatiga
			}
			else
			{
				for(uint32_t i = 0 ; i < MUESTRAS_EMG ; i++)
					valores_ADC.senal_temp[i] = DAC_12B/2;
				valores_ADC.estado_fatiga = REPOSO;
				valores_ADC.max_mag = 1.0;
				memset(valores_ADC.fft_mag,0,sizeof(valores_ADC.fft_mag));
				Calculo_Fatiga(&valores_ADC); // Actualiza el contador de reposo para reiniciar la calibracion
			}

			// 6. Paso los valores por la Cola
			xQueueOverwrite(Valores_ADC, &valores_ADC);
		}
	}
}

void Calculo_FFT(uint16_t *vector_senal, float32_t *fft_mag, float32_t *max_mag)
{
	float32_t fft_in[MUESTRAS_EMG];
	float32_t fft_out[MUESTRAS_EMG];

	uint32_t num_bins = MUESTRAS_EMG/2;

	// 1. Pasar a float y restar offset DC (2047.5f) para no aplastar los armónicos
	for(uint32_t i = 0; i < MUESTRAS_EMG ; i++)
		fft_in[i] = (float32_t)(vector_senal[i]) - (float32_t)(DAC_12B/2);

	// 2. Ejecutar FFT real y calcular magnitud de cada bin complejo
	arm_rfft_fast_f32(&fft_handler, fft_in, fft_out, 0);
	arm_cmplx_mag_f32(fft_out, fft_mag, MUESTRAS_EMG/2);
	fft_mag[0] = 0.0f;

	// 3. Buscar el pico máximo para normalizar la altura al recuadro
	uint32_t max_idx = 0;
	arm_max_f32(fft_mag, num_bins, max_mag, &max_idx);

	if((*max_mag) < 1.0f)
		(*max_mag) = 1.0f;
}

void Calculo_Fatiga(Datos_EMG *valores_ADC)
{
	static float32_t f_med_base = 0.0f;
	static float32_t f_med_filt = 0.0f;
	static float32_t suma_f_calib = 0.0f;
	static uint32_t  ventanas_activas = 0;
	static uint32_t  ventanas_reposo = 0;

	// Si el musculo esta en reposo le doy un tiempo para reinicial a calibracion
	if(valores_ADC->estado_fatiga == REPOSO)
	{
		ventanas_reposo++;
		if(ventanas_reposo >= EMG_VENTANAS_RESET)
		{
			f_med_base = 0.0f;
			f_med_filt = 0.0f;
			suma_f_calib = 0.0f;
			ventanas_activas = 0;
			ventanas_reposo = 0;
		}
		return;
	}
	ventanas_reposo = 0;

	// ------ Calculo de la frecuencia mediana ------
	float32_t potencia[MUESTRAS_EMG/2] = {0.0f};
	float32_t potencia_total = 0.0f;
	float32_t frecuencia_mediana = 0.0f;

	// Calculo la potencia de cada freucuencia y la potencia total
	for(uint32_t i =  EMG_BIN_MIN; i < EMG_BIN_MAX ; i++)
	{
		potencia[i] = (valores_ADC->fft_mag[i]) * (valores_ADC->fft_mag[i]);
		potencia_total += potencia[i];
	}

	if(potencia_total > 1.0f)
	{
		// Se busca la frecuencia de la potencia mediana
		float32_t mitad_potencia = 0.5f * potencia_total;
		float32_t acumulada = 0.0f;
		float32_t acumulada_anterior = 0.0f;

		for(uint32_t i =  EMG_BIN_MIN; i < EMG_BIN_MAX ; i++)
		{
			acumulada_anterior = acumulada;
			acumulada += potencia[i];

			if(acumulada >= mitad_potencia)
			{
				float32_t fraccion = (potencia[i] > 0.0f)? (mitad_potencia - acumulada_anterior)/(potencia[i]) : 0.0f;
				frecuencia_mediana = ((float32_t)(i-1) + fraccion) * EMG_BIN_HZ;
				break;
			}
		}

		// Calibracion basal y determinacion de la fatiga
		if(ventanas_activas < EMG_VENTANAS_CALIB)
		{
			suma_f_calib += frecuencia_mediana;
			ventanas_activas++;
			f_med_base = (suma_f_calib) / ((float32_t) ventanas_activas);
			f_med_filt = f_med_base;

		}
		else
		{
			f_med_filt = 0.8f * f_med_filt + 0.2f * frecuencia_mediana;

			if(f_med_filt < 0.8f * f_med_base)
				valores_ADC->estado_fatiga = ALTA;
			else if(f_med_filt < 0.9f * f_med_base)
				valores_ADC->estado_fatiga = MODERADA;
			else
				valores_ADC->estado_fatiga = NORMAL;
		}
	}
}

void vTaskDisplay(void *pvParameters)
{
	Datos_EMG values_ADC;
	Datos_MAX values_max30102;
	BaseType_t queue_ADC = pdFALSE, queue_MAX30102 = pdFALSE;


	while(1)
	{
		// Recivo los datos por cola y ploteo la señal temporales y su FFT
		queue_ADC = xQueueReceive(Valores_ADC,&values_ADC,0);
		// Recivo los datos BPM y SpO2 por cola y los muestro por pantalla
		queue_MAX30102 = xQueueReceive(Valores_MAX30102, &values_max30102, 0);
		vTaskDelay(pdMS_TO_TICKS(30));

		if(queue_ADC == pdPASS)
			Ploteo_Senal_Temp(&values_ADC);
		if(queue_MAX30102 == pdPASS)
			Actualizar_MAX30102(values_max30102.bpm, values_max30102.spo2);
	}
}

void Ploteo_Senal_Temp(Datos_EMG *values_ADC)
{
	ili9341_color_t color_trazo[] = {ILI9341_WHITE,ILI9341_GREEN, ILI9341_YELLOW,ILI9341_RED};

	/*// 1. Se borra la pantalla para limpiar la onda anterior
	ili9341_fill_rect(lcd, ILI9341_BLACK, TIME_EJE_X_MIN, TIME_EJE_Y_MIN, 220, TIME_MARCO_ALTURA);
	*/
	// 1. Borrado diferencial, se guardan las coordenadas y para redibujar el tramo
	// sin borrar toda la pantalla para evitar el flickering
	// 1.1. Se crea una variable para guardar el punto anterior al que se plotea
	static uint16_t prev_y[MUESTRAS_EMG] = {0};
	uint16_t x0 = TIME_X_SCALE(0);
	uint16_t y0 = TIME_Y_SCALE((values_ADC->senal_temp)[0]);

	// 3. Se recorre el vector
	for(uint32_t i = 1 ; i < MUESTRAS_EMG ; i++)
	{
		uint16_t x = TIME_X_SCALE(i); // Se escala al ancho del marco temporal
		uint16_t y = TIME_Y_SCALE((values_ADC->senal_temp)[i]);	// Se escala al alto del marco temporal

		if(prev_y[i] != 0)
			ili9341_draw_line(lcd, ILI9341_BLACK, x0, prev_y[i - 1], x, prev_y[i]);

		// Trazo de la linea
		ili9341_draw_line(lcd, color_trazo[values_ADC->estado_fatiga], x0, y0, x, y);

		prev_y[i - 1] = y0;
		x0 = x;
		y0 = y;
	}
	prev_y[MUESTRAS_EMG - 1] = y0;

	// Estado Fatiga
	ili9341_text_attr_t txt_lbl = {.font = &ili9341_font_7x10, .fg_color = color_trazo[values_ADC->estado_fatiga], .bg_color = ILI9341_BLACK, .origin_x = 232, .origin_y = 223};

	if(values_ADC->estado_fatiga == REPOSO)
			ili9341_draw_string(lcd, txt_lbl, "   REPOSO   ");
	else if(values_ADC->estado_fatiga == NORMAL)
		ili9341_draw_string(lcd, txt_lbl, " SIN FATIGA ");
	else if(values_ADC->estado_fatiga == MODERADA)
		ili9341_draw_string(lcd, txt_lbl, "FAT MODERADA");
	else
		ili9341_draw_string(lcd, txt_lbl, "  FAT ALTA  ");

	Ploteo_FFT(values_ADC->max_mag,values_ADC->fft_mag,color_trazo[values_ADC->estado_fatiga]);
}

void Ploteo_FFT(float32_t max_mag,float32_t *fft_mag, ili9341_color_t color_trazo)
{
	/* Aunque ya lo hago en Calculo_FFT,
	 * por seguridad lo vuelvo a hacer para garantizar
	 * la proteccion contra division por cero*/
	if(max_mag < 1.0f)
		max_mag = 1.0f;

	// 1. Se borra la pantalla para limpiar la onda anterior
	ili9341_fill_rect(lcd, ILI9341_BLACK, FFT_EJE_X_MIN, FFT_EJE_Y_MIN, 220, FFT_MARCO_ALTURA);

	// 2. Dibujo del espectro
	for (uint32_t i = 1; i < MUESTRAS_EMG/2; i++)
	{
	    uint16_t bar_h = (uint16_t)((fft_mag[i] * (FFT_EJE_Y_MAX - FFT_EJE_Y_MIN)) / max_mag);

	    if (bar_h > 0)
	    {
	        uint16_t x = FFT_EJE_X_MIN + (((i - 1) * (FFT_EJE_X_MAX - FFT_EJE_X_MIN)) / ((MUESTRAS_EMG/2) - 1));
	        uint16_t y = FFT_EJE_Y_MAX - bar_h;

	        ili9341_fill_rect(lcd, color_trazo, x, y, 2, bar_h);
	    }
	}
}

void Actualizar_MAX30102(uint8_t BPM ,uint8_t SpO2)
{
	char str_buf[8];

	snprintf(str_buf, sizeof(str_buf), "%3i", BPM);
	ili9341_text_attr_t txt_val = {.font = &ili9341_font_16x26, .fg_color = ILI9341_WHITE, .bg_color = ILI9341_BLACK, .origin_x = 232, .origin_y = 66};
	ili9341_draw_string(lcd, txt_val, str_buf);

	snprintf(str_buf, sizeof(str_buf), "%3i", SpO2);
	txt_val.origin_x = 232;
	txt_val.origin_y = 163;
	ili9341_draw_string(lcd, txt_val, str_buf);
}

void UI_Dibujar_Marco(void)
{
	// Se pone el fondo de la pantalla de color negro
	ili9341_fill_screen(lcd, ILI9341_BLACK);

	// Bordes exteriores y lineas divisoras del grafico
	ili9341_draw_rect(lcd, ILI9341_LIGHTGREY, 0, 0, 320, 240);									// Cuadrado exterior
	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, 0, MARCO_CABECERA_Y, 319, MARCO_CABECERA_Y);		// Linea en X para delimitar la cabecera
	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, MARCO_X, MARCO_CABECERA_Y, MARCO_X, 239);			// Linea en Y para delimitar la cabecera
	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, 0, MARCO_SENALES_Y, MARCO_X, MARCO_SENALES_Y);	// Linea en X para separar las señales temp y FFT
	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, MARCO_X, MARCO_HR_Y, 319, MARCO_HR_Y);			// Linea en Y para separar los datos de Heart Rate de las señales
	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, MARCO_X, MARCO_Ox_Y, 319, MARCO_Ox_Y);			// Linea en Y para separar los datos del oximetro de las señales

	// Header
	ili9341_text_attr_t txt_hdr = {.font = &ili9341_font_7x10, .fg_color = ILI9341_WHITE, .bg_color = ILI9341_BLACK, .origin_x = 8, .origin_y = 10};
	ili9341_draw_string(lcd, txt_hdr, "MONITOR BIOMEDICO - TD2");

	txt_hdr.fg_color = ILI9341_YELLOW;
	txt_hdr.origin_x = 195;
	ili9341_draw_string(lcd, txt_hdr, "GRUPO 5: ALTERINO");

	// Etiquetas para los graficos
	ili9341_text_attr_t txt_sub = {.font = &ili9341_font_7x10, .fg_color = ILI9341_DARKGREY, .bg_color = ILI9341_BLACK, .origin_x = 150, .origin_y = 30};
	ili9341_draw_string(lcd, txt_sub, "TIEMPO (s)");

	txt_sub.origin_y = 136;
	ili9341_draw_string(lcd, txt_sub, "FFT (Hz)");

	// Marco Heart Rate
	ili9341_text_attr_t txt_lbl = {.font = &ili9341_font_7x10, .fg_color = ILI9341_GREEN, .bg_color = ILI9341_BLACK, .origin_x = 234, .origin_y = 36};
	ili9341_draw_string(lcd, txt_lbl, "HEART RATE");

	ili9341_text_attr_t txt_val = {.font = &ili9341_font_16x26, .fg_color = ILI9341_WHITE, .bg_color = ILI9341_BLACK, .origin_x = 232, .origin_y = 66};
	ili9341_draw_string(lcd, txt_val, " 75");

	txt_lbl.fg_color = ILI9341_LIGHTGREY;
	txt_lbl.origin_x = 288;
	txt_lbl.origin_y = 80;
	ili9341_draw_string(lcd, txt_lbl, "BPM");

	// Marco Oximetro
	txt_lbl.fg_color = ILI9341_CYAN;
	txt_lbl.origin_x = 238;
	txt_lbl.origin_y = 133;
	ili9341_draw_string(lcd, txt_lbl, "SATURACION");

	txt_val.origin_x = 232;
	txt_val.origin_y = 163;
	ili9341_draw_string(lcd, txt_val, " 98");

	txt_lbl.fg_color = ILI9341_LIGHTGREY;
	txt_lbl.origin_x = 282;
	txt_lbl.origin_y = 177;
	ili9341_draw_string(lcd, txt_lbl, "%SpO2");

	// Marco Estado
	txt_lbl.fg_color = ILI9341_LIGHTGREY;
	txt_lbl.origin_x = 232;
	txt_lbl.origin_y = 223;
	ili9341_draw_string(lcd, txt_lbl, "            ");
}
