################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Drivers/BSP/MAX30102/MAX30102.c 

OBJS += \
./Drivers/BSP/MAX30102/MAX30102.o 

C_DEPS += \
./Drivers/BSP/MAX30102/MAX30102.d 


# Each subdirectory must supply rules for building sources it contributes
Drivers/BSP/MAX30102/%.o Drivers/BSP/MAX30102/%.su Drivers/BSP/MAX30102/%.cyclo: ../Drivers/BSP/MAX30102/%.c Drivers/BSP/MAX30102/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F446xx -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -I../Middlewares/ST/ARM/DSP/Inc -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/CALIBRACION/Drivers/BSP" -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/CALIBRACION/Drivers/BSP/ILI9341" -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/CALIBRACION/Drivers/BSP/MAX30102" -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/CALIBRACION/Core/APP" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Drivers-2f-BSP-2f-MAX30102

clean-Drivers-2f-BSP-2f-MAX30102:
	-$(RM) ./Drivers/BSP/MAX30102/MAX30102.cyclo ./Drivers/BSP/MAX30102/MAX30102.d ./Drivers/BSP/MAX30102/MAX30102.o ./Drivers/BSP/MAX30102/MAX30102.su

.PHONY: clean-Drivers-2f-BSP-2f-MAX30102

