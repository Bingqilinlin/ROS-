#ifndef __LED_H_
#define __LED_H_

#include "bsp_system.h"






void ws2812_init(void);
void ws2812_set_color(uint8_t r, uint8_t g, uint8_t b);

#endif