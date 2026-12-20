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
#define STACK_EMG_CTE     	((uint16_t) 8)
#define STACK_DISPLAY_CTE	((uint16_t) 4)

// --- Defines para ILI9341 ---
// Coordenadas del marco pincipal
#define MARCO_X				((uint32_t) 225)
#define MARCO_CABECERA_Y 	((uint32_t) 28)
#define MARCO_SENALES_Y		((uint32_t) 134)

#define MARCO_RMS_Y			((uint32_t) 28)
#define MARCO_sRMS_Y		((uint32_t) 81)
#define MARCO_F_MED_Y		((uint32_t) 134)
#define MARCO_sF_MED_Y		((uint32_t) 187)

// --- Coordenadas del marco de la señal temporal ---

#define TIME_EJE_X_MIN		((uint32_t) 2)
#define TIME_EJE_X_MAX 		((uint32_t) 221)
#define TIME_EJE_Y_MIN		((uint32_t) 39)
#define TIME_EJE_Y_MAX		((uint32_t) 128)

// --- Coordenadas del marco de la señal en frecuencia ---
#define FFT_EJE_X_MIN		((uint32_t) 2)
#define FFT_EJE_X_MAX 		((uint32_t) 221)
#define FFT_EJE_Y_MIN		((uint32_t) 147)
#define FFT_EJE_Y_MAX		((uint32_t) 231)
#define FFT_MARCO_ALTURA	((uint32_t) 85)

// --- MACROS para ILI9341 ---
#define TIME_X_SCALE(i)  (TIME_EJE_X_MIN + (((i) * (TIME_EJE_X_MAX - TIME_EJE_X_MIN)) / (MUESTRAS_EMG - 1)))
#define TIME_Y_SCALE(v)  (TIME_EJE_Y_MAX - (((v) * (TIME_EJE_Y_MAX - TIME_EJE_Y_MIN)) / DAC_12B))

// --- Defines para el ADC (muestreo señal EMG)
#define MUESTRAS_EMG	((uint32_t) 128)
#define	DAC_12B			((uint32_t) 4095)	// DAC de 12 bits 4095 puntos
#define	VENTANAS_CALIB	((uint32_t) 10)

// Defines para el Filtro notch
#define NOTCH_IIR_TAPS 		((uint8_t) 5)

// --- Defines para detección de fatiga EMG ---
#define EMG_FS_HZ               ((float32_t) 1000.0f)
#define EMG_BIN_HZ              ((float32_t) (EMG_FS_HZ / (float32_t)MUESTRAS_EMG)) // 7.8125 Hz
#define EMG_BIN_MIN             ((uint32_t) 3)      // ~23.4 Hz (evita deriva de baja frecuencia)
#define EMG_BIN_MAX             ((uint32_t) 58)     // ~453.1 Hz (límite superior EMG)

typedef enum {
	ESPERA = 0,
	CAPTURANDO,
	LISTO
} CALIB_ESTADO_t;

typedef struct {
    // Variables para guardar la señal
	uint16_t  senal_temp[MUESTRAS_EMG];    // 128 muestras en el tiempo
    float32_t fft_mag[MUESTRAS_EMG / 2];   // 64 magnitudes de la FFT
    float32_t max_mag;                     // Pico máximo para normalizar

    // Variables para la calibracion
    float32_t 		rms_media;
    float32_t 		rms_std;
    float32_t 		fmed_media;
    float32_t 		fmed_std;
    CALIB_ESTADO_t	estado;
} Datos_EMG;


// Declaracion de las tareas
static void vTaskInit(void *pvParameters);
static void vTaskCalibEMG(void *pvParameters);
static void vTaskDisplay(void *pvParameters);

// Declaracion de funciones
void Ploteo_Senal_Temp(Datos_EMG *values_ADC);
void Calculo_FFT(uint16_t *vector_senal, float32_t *fft_mag, float32_t *max_mag);
float32_t Calcular_Frecuencia_Mediana(const float32_t *fft_mag);
void Ploteo_FFT(float32_t max_mag,float32_t *fft_mag, ili9341_color_t color_trazo);
void UI_Dibujar_Marco(void);

QueueHandle_t Valores_ADC, Cola_ADC_ISR, Cola_Boton;

ili9341_t *lcd;
arm_rfft_fast_instance_f32 fft_handler;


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
	Cola_Boton = xQueueCreate(1, sizeof(CALIB_ESTADO_t));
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

	// Notch para eliminar la componente de 50 Hz del la señal EMG
	arm_biquad_cascade_df1_init_f32(&S_iir_notch, 1, (float32_t *)irr_notch_coeffs, notch_state);

	xTaskCreate(vTaskCalibEMG, "calibracion de la cadena de adquisicion de datos", configMINIMAL_STACK_SIZE * STACK_EMG_CTE, NULL, tskIDLE_PRIORITY + PRIORIDAD_MEDIA, NULL);
	xTaskCreate(vTaskDisplay, "display", configMINIMAL_STACK_SIZE * STACK_DISPLAY_CTE, NULL, tskIDLE_PRIORITY + PRIORIDAD_BAJA, NULL);

	vTaskDelete(NULL);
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

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	if(GPIO_Pin == B1_Pin)
	{
		CALIB_ESTADO_t Estado = CAPTURANDO;
		BaseType_t xHigherPriorityTaskWoken = pdFALSE;
		xQueueOverwriteFromISR(Cola_Boton,&Estado,&xHigherPriorityTaskWoken);
		portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
	}
}

void vTaskCalibEMG(void *pvParameters)
{
	static uint16_t  adc_dma_buf[2 * MUESTRAS_EMG] = {0};
	static float32_t rms_buf[VENTANAS_CALIB] = {0};
	static float32_t fmed_buf[VENTANAS_CALIB] = {0};
	static uint32_t  calib_indx = 0;

	float32_t emg_in[MUESTRAS_EMG];
	float32_t emg_out[MUESTRAS_EMG];
	float32_t rms = 0.0f;
	float32_t fmed = 0.0f;
	float32_t componente_dc = 0.0f;
	uint32_t  offset = 0;

	Datos_EMG valores_ADC = {0};

	// Inicializo el ADC con su Timer que lo controla
	HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_dma_buf, 2 * MUESTRAS_EMG);
	HAL_TIM_Base_Start(&htim2);

	while(1)
	{
		if(xQueueReceive(Cola_ADC_ISR,&offset,portMAX_DELAY) == pdPASS)
		{
			// Recepcion de la calibracion
			if(xQueueReceive(Cola_Boton, &(valores_ADC.estado), 0) == pdPASS)
				calib_indx = 0;

			// 1. Paso los valores leidos por el ADC de uint16_t a float32_t
			for(uint32_t i = 0 ; i < MUESTRAS_EMG ; i++)
				emg_in[i] = adc_dma_buf[offset + i];

			// 1.1 Elimino la componente de continua
			componente_dc = 0.0f;

			arm_mean_f32(emg_in, MUESTRAS_EMG, &componente_dc);
			arm_offset_f32(emg_in, -componente_dc, emg_in, MUESTRAS_EMG);

			// 2. Filtro la señal con un notch 50Hz
			arm_biquad_cascade_df1_f32(&S_iir_notch, emg_in, emg_out, MUESTRAS_EMG);
			arm_rms_f32(emg_out, MUESTRAS_EMG, &rms);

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
			fmed = Calcular_Frecuencia_Mediana(valores_ADC.fft_mag);

			// 5. Acumulacion de las 10 ventanas
			if(valores_ADC.estado == CAPTURANDO)
			{
				rms_buf[calib_indx] = rms;
				fmed_buf[calib_indx] = fmed;
				calib_indx++;

				if(calib_indx == VENTANAS_CALIB)
				{
					arm_mean_f32(rms_buf, VENTANAS_CALIB, &(valores_ADC.rms_media));
					arm_std_f32(rms_buf, VENTANAS_CALIB, &(valores_ADC.rms_std));
					arm_mean_f32(fmed_buf, VENTANAS_CALIB, &(valores_ADC.fmed_media));
					arm_std_f32(fmed_buf, VENTANAS_CALIB, &(valores_ADC.fmed_std));

					valores_ADC.estado = LISTO;
				}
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

float32_t Calcular_Frecuencia_Mediana(const float32_t *fft_mag)
{
	float32_t potencia[MUESTRAS_EMG/2] = {0.0f};
	float32_t potencia_total = 0.0f;

	for(uint32_t k = EMG_BIN_MIN ; k < EMG_BIN_MAX ; k++)
	{
		potencia[k] = fft_mag[k] * fft_mag[k];
		potencia_total += potencia[k];
	}

	if(potencia_total <= 1.0f)
		return 0.0f;

	float32_t mitad_potencia = 0.5f * potencia_total;
	float32_t acumulada = 0.0f;
	float32_t acumulada_anterior = 0.0f;

	for(uint32_t k = EMG_BIN_MIN ; k < EMG_BIN_MAX ; k++)
	{
		acumulada_anterior = acumulada;
		acumulada += potencia[k];

		if(acumulada >= mitad_potencia)
		{
			float32_t fraccion = (potencia[k] > 0.0f)? ((mitad_potencia - acumulada_anterior)/potencia[k]) : 0.0f;
			return (((float32_t) k + fraccion) * EMG_BIN_HZ);
		}
	}

	return 0.0f;
}

void vTaskDisplay(void *pvParameters)
{
	Datos_EMG values_ADC;
	char str_buf[16];

	while(1)
	{
		// Recivo los datos por cola y ploteo la señal temporales y su FFT
		if(xQueueReceive(Valores_ADC,&values_ADC,portMAX_DELAY) == pdPASS)
		{
			Ploteo_Senal_Temp(&values_ADC);

			if(values_ADC.estado == LISTO)
			{
				snprintf(str_buf, sizeof(str_buf), "%9.2f", values_ADC.rms_media);
				ili9341_text_attr_t txt_val = {.font = &ili9341_font_7x10, .fg_color = ILI9341_WHITE, .bg_color = ILI9341_BLACK, .origin_x = 250, .origin_y = MARCO_RMS_Y + 30};
				ili9341_draw_string(lcd, txt_val, str_buf);

				snprintf(str_buf, sizeof(str_buf), "%9.2f", values_ADC.rms_std);
				txt_val.origin_y = MARCO_sRMS_Y + 30;
				ili9341_draw_string(lcd, txt_val, str_buf);

				snprintf(str_buf, sizeof(str_buf), "%9.2f", values_ADC.fmed_media);
				txt_val.origin_y = MARCO_F_MED_Y + 30;
				ili9341_draw_string(lcd, txt_val, str_buf);

				snprintf(str_buf, sizeof(str_buf), "%9.2f", values_ADC.fmed_std);
				txt_val.origin_y = MARCO_sF_MED_Y + 30;
				ili9341_draw_string(lcd, txt_val, str_buf);
			}
		}
	}
}

void Ploteo_Senal_Temp(Datos_EMG *values_ADC)
{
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
		ili9341_draw_line(lcd, ILI9341_GREEN, x0, y0, x, y);

		prev_y[i - 1] = y0;
		x0 = x;
		y0 = y;
	}
	prev_y[MUESTRAS_EMG - 1] = y0;

	Ploteo_FFT(values_ADC->max_mag,values_ADC->fft_mag,ILI9341_GREEN);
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

void UI_Dibujar_Marco(void)
{
	// Se pone el fondo de la pantalla de color negro
	ili9341_fill_screen(lcd, ILI9341_BLACK);

	// Bordes exteriores y lineas divisoras del grafico
	ili9341_draw_rect(lcd, ILI9341_LIGHTGREY, 0, 0, 320, 240);									// Cuadrado exterior
	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, 0, MARCO_CABECERA_Y, 319, MARCO_CABECERA_Y);		// Linea en X para delimitar la cabecera
	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, MARCO_X, MARCO_CABECERA_Y, MARCO_X, 239);			// Linea en Y para delimitar la cabecera

	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, 0, MARCO_SENALES_Y, MARCO_X, MARCO_SENALES_Y);	// Linea en X para separar las señales temp y FFT

	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, MARCO_X, MARCO_RMS_Y, 319, MARCO_RMS_Y);			// Linea en x para separar la cabecera del marco RMS
	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, MARCO_X, MARCO_sRMS_Y, 319, MARCO_sRMS_Y);		// Linea en x para separar el marco RMS del marco sRMS

	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, MARCO_X, MARCO_F_MED_Y, 319, MARCO_F_MED_Y);			// Linea en x para separar el marco sRMS del marco de f mediana
	ili9341_draw_line(lcd, ILI9341_LIGHTGREY, MARCO_X, MARCO_sF_MED_Y, 319, MARCO_sF_MED_Y);		// Linea en x para separar el marco de f mediana de sf mediana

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

	// Marco RMS
	ili9341_text_attr_t txt_lbl = {.font = &ili9341_font_7x10, .fg_color = ILI9341_GREEN, .bg_color = ILI9341_BLACK, .origin_x = 234, .origin_y = MARCO_RMS_Y + 8};
	ili9341_draw_string(lcd, txt_lbl, "RMS media");

	// Marco desvio estandar RMS
	txt_lbl.fg_color = ILI9341_LIGHTGREY;
	txt_lbl.origin_y = MARCO_sRMS_Y + 8;
	ili9341_draw_string(lcd, txt_lbl, "stdev RMS");

	// Marco media de la f mediana
	txt_lbl.fg_color = ILI9341_CYAN;
	txt_lbl.origin_y = MARCO_F_MED_Y + 8;
	ili9341_draw_string(lcd, txt_lbl, "media fmed");

	// Marco desvio estandar de f mediana
	txt_lbl.fg_color = ILI9341_LIGHTGREY;
	txt_lbl.origin_y = MARCO_sF_MED_Y + 8;
	ili9341_draw_string(lcd, txt_lbl, "stdev fmed");
}
