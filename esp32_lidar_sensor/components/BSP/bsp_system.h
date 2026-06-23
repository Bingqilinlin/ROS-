#ifndef __BSP_SYSTEM_H_
#define __BSP_SYSTEM_H_


#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"

#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_timer.h"



#include "esp_http_client.h"  
#include "lwip/sockets.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "nvs.h"

#include <stdio.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>

#include "wifi_sta.h"       // WiFi 管理接口
#include "tcp_server.h"     // TCP Server 接口
#include "lidar.h"          // 雷达接口

extern bool init_ok;

#endif // __BSP_SYSTEM_H_