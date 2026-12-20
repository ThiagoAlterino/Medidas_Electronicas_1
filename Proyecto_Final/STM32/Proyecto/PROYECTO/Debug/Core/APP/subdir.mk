################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/APP/app.c 

OBJS += \
./Core/APP/app.o 

C_DEPS += \
./Core/APP/app.d 


# Each subdirectory must supply rules for building sources it contributes
Core/APP/%.o Core/APP/%.su Core/APP/%.cyclo: ../Core/APP/%.c Core/APP/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F446xx -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -I../Middlewares/ST/ARM/DSP/Inc -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/PROYECTO/Drivers/BSP" -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/PROYECTO/Drivers/BSP/ILI9341" -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/PROYECTO/Drivers/BSP/MAX30102" -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/PROYECTO/Core/APP" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Core-2f-APP

clean-Core-2f-APP:
	-$(RM) ./Core/APP/app.cyclo ./Core/APP/app.d ./Core/APP/app.o ./Core/APP/app.su

.PHONY: clean-Core-2f-APP

