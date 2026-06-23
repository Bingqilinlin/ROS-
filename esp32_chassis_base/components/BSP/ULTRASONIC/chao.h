#ifndef _CHAO_H_
#define _CHAO_H_

#include "bsp_system.h"
#include "ultrasonic.h"


uint32_t get_distance_cm(void);
void chao_init(void);
void buzzer_init(void);
void alert_task(void *pvParameters);

#endif