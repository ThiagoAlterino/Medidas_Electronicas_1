################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Drivers/BSP/ILI9341/ILI9341.c \
../Drivers/BSP/ILI9341/ILI9341_Font.c \
../Drivers/BSP/ILI9341/ILI9341_GFX.c 

OBJS += \
./Drivers/BSP/ILI9341/ILI9341.o \
./Drivers/BSP/ILI9341/ILI9341_Font.o \
./Drivers/BSP/ILI9341/ILI9341_GFX.o 

C_DEPS += \
./Drivers/BSP/ILI9341/ILI9341.d \
./Drivers/BSP/ILI9341/ILI9341_Font.d \
./Drivers/BSP/ILI9341/ILI9341_GFX.d 


# Each subdirectory must supply rules for building sources it contributes
Drivers/BSP/ILI9341/%.o Drivers/BSP/ILI9341/%.su Drivers/BSP/ILI9341/%.cyclo: ../Drivers/BSP/ILI9341/%.c Drivers/BSP/ILI9341/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F446xx -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -I../Middlewares/ST/ARM/DSP/Inc -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/PROYECTO/Drivers/BSP" -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/PROYECTO/Drivers/BSP/ILI9341" -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/PROYECTO/Drivers/BSP/MAX30102" -I"/home/thiago/STM32CubeIDE/workspace_1.19.0/PROYECTO/Core/APP" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Drivers-2f-BSP-2f-ILI9341

clean-Drivers-2f-BSP-2f-ILI9341:
	-$(RM) ./Drivers/BSP/ILI9341/ILI9341.cyclo ./Drivers/BSP/ILI9341/ILI9341.d ./Drivers/BSP/ILI9341/ILI9341.o ./Drivers/BSP/ILI9341/ILI9341.su ./Drivers/BSP/ILI9341/ILI9341_Font.cyclo ./Drivers/BSP/ILI9341/ILI9341_Font.d ./Drivers/BSP/ILI9341/ILI9341_Font.o ./Drivers/BSP/ILI9341/ILI9341_Font.su ./Drivers/BSP/ILI9341/ILI9341_GFX.cyclo ./Drivers/BSP/ILI9341/ILI9341_GFX.d ./Drivers/BSP/ILI9341/ILI9341_GFX.o ./Drivers/BSP/ILI9341/ILI9341_GFX.su

.PHONY: clean-Drivers-2f-BSP-2f-ILI9341

