/*
 * ILI9341.h
 *
 *  Created on: Oct 4, 2026
 *      Author: thiago
 */

#ifndef BSP_ILI9341_ILI9341_H_
#define BSP_ILI9341_ILI9341_H_

// ----------------------------------------------------------------- includes --

#include "stm32f4xx_hal.h"

// ------------------------------------------------------------------ defines --

#define __GPIO_PIN_CLR__     GPIO_PIN_RESET
#define __GPIO_PIN_SET__     GPIO_PIN_SET

#define __SPI_MAX_DELAY__    HAL_MAX_DELAY
#define __SPI_TX_BLOCK_MAX__ (1U * 1024U) // 1024 16-bit words (2 KiB)

// ------------------------------------------------------------------- macros --

#define __MSBYTEu16(u) (uint8_t)(((uint16_t)(u) >> 8U) & 0xFF)
#define __LSBYTEu16(u) (uint8_t)(((uint16_t)(u)      ) & 0xFF)

// convert value at addr to little-endian (16-bit)
#define __LEu16(addr)                                      \
    ( ( (((uint16_t)(*(((uint8_t *)(addr)) + 1)))      ) | \
        (((uint16_t)(*(((uint8_t *)(addr)) + 0))) << 8U) ) )

// convert value at addr to little-endian (32-bit)
#define __LEu32(addr)                                       \
    ( ( (((uint32_t)(*(((uint8_t *)(addr)) + 3)))       ) | \
        (((uint32_t)(*(((uint8_t *)(addr)) + 2))) <<  8U) | \
        (((uint32_t)(*(((uint8_t *)(addr)) + 1))) << 16U) | \
        (((uint32_t)(*(((uint8_t *)(addr)) + 0))) << 24U) ) )

#define __SWAP(t, a, b) { t s; s = a; a = b; b = s; }

// resulting integer width given as t, e.g. __FROUND(uint16_t, -1.3)
#define __FROUND(t, x) ((x) < 0.0F ? -((t)((-(x)) + 0.5F)) : (t)((x) + 0.5F))
#define __FABS(v) ((v) < 0.0F ? -(v) : (v))

#define ibOK(x)  (0 != !!(x))
#define ibNOT(x) (0 == !!(x))

// ----------------------------------------------------------- exported types --

typedef struct ili9341 ili9341_t;

typedef enum
{
  ibFalse = 0, ibNo  = ibFalse,
  ibTrue  = 1, ibYes = ibTrue,
}
ili9341_bool_t;

typedef ili9341_bool_t ibool_t; // short-hand alias

typedef struct
{
  union
  {
    uint16_t x;
    uint16_t width;
  };
  union
  {
    uint16_t y;
    uint16_t height;
  };
}
ili9341_two_dimension_t;

typedef enum
{
  // orientation is based on position of board pins when looking at the screen
  isoNONE                     = -1,
  isoDown,   isoPortrait      = isoDown,  // = 0
  isoRight,  isoLandscape     = isoRight, // = 1
  isoUp,     isoPortraitFlip  = isoUp,    // = 2
  isoLeft,   isoLandscapeFlip = isoLeft,  // = 3
  isoCOUNT                                // = 4
}
ili9341_screen_orientation_t;

typedef enum
{
  issNONE = -1,
  issDisplayTFT,  // = 0
  issCOUNT        // = 1
}
ili9341_spi_slave_t;

typedef HAL_StatusTypeDef ili9341_status_t;

struct ili9341
{
  SPI_HandleTypeDef *spi_hal;

  GPIO_TypeDef *reset_port;
  uint16_t      reset_pin;
  GPIO_TypeDef *tft_select_port;
  uint16_t      tft_select_pin;
  GPIO_TypeDef *data_command_port;
  uint16_t      data_command_pin;

  ili9341_screen_orientation_t orientation;
  ili9341_two_dimension_t      screen_size;
};

// ------------------------------------------------------- exported variables --

/* nothing */

// ------------------------------------------------------- exported functions --

ili9341_t *ili9341_new(

    SPI_HandleTypeDef *spi_hal,

    GPIO_TypeDef *reset_port,        uint16_t reset_pin,
    GPIO_TypeDef *tft_select_port,   uint16_t tft_select_pin,
    GPIO_TypeDef *data_command_port, uint16_t data_command_pin,

    ili9341_screen_orientation_t orientation);

void ili9341_spi_tft_select(ili9341_t *lcd);
void ili9341_spi_tft_release(ili9341_t *lcd);
void ili9341_spi_slave_select(ili9341_t *lcd,
    ili9341_spi_slave_t spi_slave);
void ili9341_spi_slave_release(ili9341_t *lcd,
    ili9341_spi_slave_t spi_slave);

void ili9341_spi_write_command(ili9341_t *lcd,
    ili9341_spi_slave_t spi_slave, uint8_t command);
void ili9341_spi_write_data(ili9341_t *lcd,
    ili9341_spi_slave_t spi_slave, uint16_t data_sz, uint8_t data[]);
void ili9341_spi_write_data_read(ili9341_t *lcd,
    ili9341_spi_slave_t spi_slave,
    uint16_t data_sz, uint8_t tx_data[], uint8_t rx_data[]);
void ili9341_spi_write_command_data(ili9341_t *lcd,
    ili9341_spi_slave_t spi_slave, uint8_t command, uint16_t data_sz, uint8_t data[]);

#endif /* BSP_ILI9341_ILI9341_H_ */
