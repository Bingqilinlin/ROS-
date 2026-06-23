#pragma once

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

// 最大支持保存的 WiFi 配置数量
#define MAX_WIFI_CONFIGS 5

/**
 * @brief 初始化 WiFi 栈和 NVS
 */
void wifi_manager_init(void);

/**
 * @brief 注册一个新的 WiFi 配置并保存到 NVS
 * * @param ssid WiFi 名称
 * @param password WiFi 密码
 * @return esp_err_t ESP_OK 表示成功
 */
esp_err_t wifi_manager_add_sta_config(const char *ssid, const char *password);

/**
 * @brief 扫描周围环境，自动选择信号最强且已注册的 WiFi 进行连接
 * * @return true 找到匹配的 WiFi 并发起连接
 * @return false 未找到任何已注册的 WiFi
 */
bool wifi_manager_connect_best_sta(void);

esp_err_t wifi_manager_delete_sta_config(const char *ssid);

#ifdef __cplusplus
}
#endif
