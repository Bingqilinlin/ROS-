#ifndef _LIDAR_H_
#define _LIDAR_H_



#include "bsp_system.h"

static void lidar_data_processing_task(void *pvParameters);
esp_err_t lidar_uart_init(int baudrate, int tx_pin, int rx_pin);
void lidar_app_task(void);

#endif