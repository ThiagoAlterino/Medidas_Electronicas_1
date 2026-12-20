/*
 * app.h
 *
 *  Created on: Dec 13, 2026
 *      Author: thiago
 */

#ifndef APP_APP_H_
#define APP_APP_H_

#include "main.h"

// --- Includes para FREERTOS ---
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

// --- Includes para ILI9341 ---
#include "arm_math.h"
#include <string.h>

#include "ILI9341.h"
#include "ILI9341_GFX.h"
#include "math.h"
#include <stdio.h>

extern ADC_HandleTypeDef hadc1;
extern SPI_HandleTypeDef hspi2;
extern TIM_HandleTypeDef htim2;

void app_init(void);

#endif /* APP_APP_H_ */
