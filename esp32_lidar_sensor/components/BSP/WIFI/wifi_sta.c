#include "esp_mac.h"
#include "wifi_sta.h"

static const char *TAG = "wifi_ap";

// ===================== AP 模式配置 =====================
#define ESP_WIFI_SSID      "Bingqilinlin"  // 你的热点名称
#define ESP_WIFI_PASS      "12345678"          // 你的热点密码（至少8位）
#define ESP_WIFI_CHANNEL   6                   // 信道
#define MAX_STA_CONN       4                   // 最大允许连接数量

/**
 * @brief WiFi 事件处理回调
 */
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data) {
    if (event_id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
        ESP_LOGI(TAG, "新设备连入! MAC: "MACSTR", AID=%d", MAC2STR(event->mac), event->aid);
    } else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) {
        wifi_event_ap_stadisconnected_t* event = (wifi_event_ap_stadisconnected_t*) event_data;
        ESP_LOGI(TAG, "设备已断开连接, MAC: "MACSTR", AID=%d", MAC2STR(event->mac), event->aid);
    }
}

/**
 * @brief 初始化 ESP32 为 AP 模式
 */
void wifi_manager_init(void) {
    // 1. 初始化 NVS（存储配置的基础） [cite: 97]
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 2. 初始化 TCP/IP 协议栈 
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    // 创建默认的 AP 接口，不再是 Sta 
    esp_netif_t *p_netif = esp_netif_create_default_wifi_ap();

    // 如果你想手动设置 AP 的 IP 地址（默认通常是 192.168.4.1）
    // 这里可以保持默认，上位机连接后直接找 192.168.4.1 即可
    // 2. 停止 DHCP 服务，以便修改静态 IP
    esp_netif_dhcps_stop(p_netif);

    // 3. 设置静态 IP 信息
    esp_netif_ip_info_t ip_info;
    memset(&ip_info, 0, sizeof(esp_netif_ip_info_t));
    IP4_ADDR(&ip_info.ip, 192, 168, 43, 100);       // 将 AP 自己的 IP 设为 43.100
    IP4_ADDR(&ip_info.gw, 192, 168, 43, 1);       // 网关也是自己
    IP4_ADDR(&ip_info.netmask, 255, 255, 255, 0); // 子网掩码
    
    esp_netif_set_ip_info(p_netif, &ip_info);

    // 4. 重新启动 DHCP 服务
    esp_netif_dhcps_start(p_netif);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // 3. 注册事件处理
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, 
                                                        ESP_EVENT_ANY_ID, 
                                                        &wifi_event_handler, 
                                                        NULL, 
                                                        NULL));

    // 4. 配置 AP 参数
    wifi_config_t wifi_config = {
        .ap = {
            .ssid = ESP_WIFI_SSID,
            .ssid_len = strlen(ESP_WIFI_SSID),
            .channel = ESP_WIFI_CHANNEL,
            .password = ESP_WIFI_PASS,
            .max_connection = MAX_STA_CONN,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK, // 使用 WPA2 加密
            .beacon_interval = 50 // 默认100ms，可以尝试减小到 50（但不建议太低）
        },
    };

    // 如果密码为空，则设置为开放网络
    if (strlen(ESP_WIFI_PASS) == 0) {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP)); // 设置为 AP 模式
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi AP 模式启动完成。");
    ESP_LOGI(TAG, "SSID: %s", ESP_WIFI_SSID);
    ESP_LOGI(TAG, "Password: %s", ESP_WIFI_PASS);
}