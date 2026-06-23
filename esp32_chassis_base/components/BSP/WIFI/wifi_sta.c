
#include "wifi_sta.h"
#include "esp_http_client.h"  // 新增：HTTP客户端头文件

static const char *TAG = "wifi_manager";

// 定义 WiFi 凭证结构体
typedef struct {
    char ssid[32];
    char password[64];
} wifi_credential_t;

// 存储在内存中的配置列表
static wifi_credential_t s_credentials[MAX_WIFI_CONFIGS];
static uint8_t s_credential_count = 0;

#define NVS_NAMESPACE "wifi_mgr"
#define NVS_KEY_CREDS "creds"
#define NVS_KEY_COUNT "count"


// --- 新增：DrCOM 认证函数 ---
static void drcom_auth_task(void *pvParameters) {
    // 这里直接复制你在浏览器里成功的那个URL
    // 注意：如果账号密码有变，请修改这里的 DDDDD 和 upass 参数
    char *auth_url = "http://10.1.4.131/drcom/login?callback=dr1005&DDDDD=2212230107&upass=10005X&0MKKey=123456&R1=0&R2=&R3=0&R6=0&para=00&v6ip=&login_t=0&js_status=0&is_page=1&is_page_new=7944&terminal_type=1&lang=zh-cn&rcn=AgwG57fJ&jsVersion=4.2.1&v=7972&lang=zh";

    ESP_LOGI(TAG, "开始进行 DrCOM 校园网认证...");

    // 配置 HTTP 客户端
    esp_http_client_config_t config = {
        .url = auth_url,
        .method = HTTP_METHOD_GET,
        .timeout_ms = 10000, // 10秒超时
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    
    // 执行 HTTP GET 请求
    esp_err_t err = esp_http_client_perform(client);

    if (err == ESP_OK) {
        int status_code = esp_http_client_get_status_code(client);
        int content_length = esp_http_client_get_content_length(client);
        ESP_LOGI(TAG, "认证请求发送成功! Status = %d, content_length = %d", status_code, content_length);
        // 通常状态码 200 或 302 代表服务器处理了请求，此时应该就能上网了
    } else {
        ESP_LOGE(TAG, "认证请求失败: %s", esp_err_to_name(err));
    }

    // 清理资源并删除任务
    esp_http_client_cleanup(client);
    vTaskDelete(NULL);
}



// WiFi 事件处理回调
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "WiFi STA 模式已启动");
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "WiFi 连接断开，尝试重连...");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "成功获取 IP 地址: " IPSTR, IP2STR(&event->ip_info.ip));

        // 新增：获取IP后，创建一个高优先级任务去执行 HTTP 认证
        // 注意：不要在事件回调里直接做网络请求，要开新任务
        //xTaskCreate(&drcom_auth_task, "drcom_auth", 8192, NULL, 5, NULL);
    }
}

// 从 NVS 加载 WiFi 配置
static void load_credentials_from_nvs(void) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &my_handle);
    if (err != ESP_OK) return;

    err = nvs_get_u8(my_handle, NVS_KEY_COUNT, &s_credential_count);
    if (err == ESP_OK && s_credential_count > 0) {
        size_t required_size = sizeof(wifi_credential_t) * MAX_WIFI_CONFIGS;
        nvs_get_blob(my_handle, NVS_KEY_CREDS, s_credentials, &required_size);
        ESP_LOGI(TAG, "从 NVS 加载了 %d 个 WiFi 配置", s_credential_count);
    }
    nvs_close(my_handle);
}

// 保存 WiFi 配置到 NVS
static esp_err_t save_credentials_to_nvs(void) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &my_handle);
    if (err != ESP_OK) return err;

    nvs_set_u8(my_handle, NVS_KEY_COUNT, s_credential_count);
    nvs_set_blob(my_handle, NVS_KEY_CREDS, s_credentials, sizeof(wifi_credential_t) * MAX_WIFI_CONFIGS);
    nvs_commit(my_handle);
    nvs_close(my_handle);
    return ESP_OK;
}

void wifi_manager_init(void) {
    // 1. 初始化 NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 加载历史配置
    load_credentials_from_nvs();

    // 2. 初始化网络接口和 WiFi
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // 注册事件处理
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
}

esp_err_t wifi_manager_add_sta_config(const char *ssid, const char *password) {
    if (ssid == NULL || strlen(ssid) == 0) return ESP_ERR_INVALID_ARG;

    // 检查是否已存在，如果存在则更新密码
    for (int i = 0; i < s_credential_count; i++) {
        if (strcmp(s_credentials[i].ssid, ssid) == 0) {
            strncpy(s_credentials[i].password, password, sizeof(s_credentials[i].password) - 1);
            return save_credentials_to_nvs();
        }
    }

    // 检查容量
    if (s_credential_count >= MAX_WIFI_CONFIGS) {
        ESP_LOGW(TAG, "WiFi 配置列表已满，覆盖最早的配置");
        // 简单策略：移动数组，覆盖索引0
        for(int i = 1; i < MAX_WIFI_CONFIGS; i++) {
            s_credentials[i-1] = s_credentials[i];
        }
        s_credential_count--;
    }

    // 新增配置
    strncpy(s_credentials[s_credential_count].ssid, ssid, sizeof(s_credentials[s_credential_count].ssid) - 1);
    strncpy(s_credentials[s_credential_count].password, password, sizeof(s_credentials[s_credential_count].password) - 1);
    s_credential_count++;

    ESP_LOGI(TAG, "已注册 WiFi 配置: %s", ssid);
    return save_credentials_to_nvs();
}

esp_err_t wifi_manager_delete_sta_config(const char *ssid) {
    if (ssid == NULL || strlen(ssid) == 0) return ESP_ERR_INVALID_ARG;

    int target_idx = -1;

    // 1. 查找目标 SSID 的索引
    for (int i = 0; i < s_credential_count; i++) {
        if (strcmp(s_credentials[i].ssid, ssid) == 0) {
            target_idx = i;
            break;
        }
    }

    if (target_idx == -1) {
        ESP_LOGW(TAG, "未找到名为 %s 的配置，无需删除", ssid);
        return ESP_ERR_NOT_FOUND;
    }

    // 2. 移动数组元素（覆盖掉要删除的那一项）
    for (int i = target_idx; i < s_credential_count - 1; i++) {
        s_credentials[i] = s_credentials[i + 1];
    }

    // 3. 更新计数并清空最后一项的内存（可选，但更安全）
    s_credential_count--;
    memset(&s_credentials[s_credential_count], 0, sizeof(wifi_credential_t));

    ESP_LOGI(TAG, "已从内存中删除 WiFi: %s", ssid);

    // 4. 同步到 NVS
    return save_credentials_to_nvs();
}

bool wifi_manager_connect_best_sta(void) {
    if (s_credential_count == 0) {
        ESP_LOGW(TAG, "没有注册的 WiFi 配置，无法连接。");
        return false;
    }

    // 扫描周围环境 (阻塞式扫描)
    wifi_scan_config_t scan_config = { .ssid = 0, .bssid = 0, .channel = 0, .show_hidden = true };
    ESP_LOGI(TAG, "开始扫描周围环境...");
    ESP_ERROR_CHECK(esp_wifi_scan_start(&scan_config, true));

    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    if (ap_count == 0) {
        ESP_LOGW(TAG, "未扫描到任何 AP。");
        return false;
    }

    wifi_ap_record_t *ap_info = (wifi_ap_record_t *)malloc(sizeof(wifi_ap_record_t) * ap_count);
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&ap_count, ap_info));

    ESP_LOGI(TAG, "共扫描到 %d 个 AP。寻找最佳匹配...", ap_count);

    int best_match_idx = -1;
    int best_rssi = -127;

    // 比对扫描结果和已注册的配置，找信号最强的一个
    for (int i = 0; i < ap_count; i++) {
        for (int j = 0; j < s_credential_count; j++) {
            if (strcmp((char *)ap_info[i].ssid, s_credentials[j].ssid) == 0) {
                if (ap_info[i].rssi > best_rssi) {
                    best_rssi = ap_info[i].rssi;
                    best_match_idx = j;
                }
            }
        }
    }

    free(ap_info);

    if (best_match_idx >= 0) {
        ESP_LOGI(TAG, "找到最佳信号 WiFi: %s (RSSI: %d)", s_credentials[best_match_idx].ssid, best_rssi);
        
        // 配置并连接
        wifi_config_t wifi_config = {0};
        strncpy((char *)wifi_config.sta.ssid, s_credentials[best_match_idx].ssid, sizeof(wifi_config.sta.ssid));
        strncpy((char *)wifi_config.sta.password, s_credentials[best_match_idx].password, sizeof(wifi_config.sta.password));
        
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
        ESP_ERROR_CHECK(esp_wifi_connect());
        return true;
    }

    ESP_LOGW(TAG, "周围没有扫描到任何已注册的 WiFi。");
    return false;
}
