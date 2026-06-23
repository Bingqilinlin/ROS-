/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "bsp_system.h"
static const char *TAG = "main";
bool init_ok = false;
void app_main(void)
{
   ESP_LOGI(TAG, "系统启动...");

    
// 1. 初始化 WiFi 和 NVS
    wifi_manager_init();

    vTaskDelay(pdMS_TO_TICKS(5000));// 等待 WiFi 连接稳定，
   
    // 4. 初始化激光雷达串口
    lidar_uart_init(115200, 10, 9);

    // 5. 启动雷达数据处理任务
    lidar_app_task();
    vTaskDelay(pdMS_TO_TICKS(5000));// 等待 WiFi 连接稳定，确保 TCP Server 已经启动
    // 3. 启动 TCP 服务器任务
    tcp_server_init();
    ESP_LOGI(TAG, "剩余空闲堆栈: %d 字节\n", xPortGetFreeHeapSize());	//打印剩余堆栈大小

    ESP_LOGI(TAG, "系统初始化完成，进入主循环...");
}
