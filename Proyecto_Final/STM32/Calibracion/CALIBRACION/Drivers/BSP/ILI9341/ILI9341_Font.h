/*
 * ILI9341_Font.h
 *
 *  Created on: Oct 5, 2026
 *      Author: thiago
 */

#ifndef BSP_ILI9341_ILI9341_FONT_H_
#define BSP_ILI9341_ILI9341_FONT_H_

// ----------------------------------------------------------------- includes --

#include <stdint.h>

// ------------------------------------------------------------------ defines --

/* nothing */

// ------------------------------------------------------------------- macros --

/* nothing */

// ----------------------------------------------------------- exported types --

typedef struct
{
    const uint8_t width;
    const uint8_t height;
    const uint16_t glyph[];
}
ili9341_font_t;

// ------------------------------------------------------- exported variables --

extern ili9341_font_t const ili9341_font_7x10;
extern ili9341_font_t const ili9341_font_11x18;
extern ili9341_font_t const ili9341_font_16x26;

// ------------------------------------------------------- exported functions --

uint8_t glyph_index(unsigned char glyph);

#endif /* BSP_ILI9341_ILI9341_FONT_H_ */
