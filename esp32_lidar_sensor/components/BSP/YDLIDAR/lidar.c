
#include "lidar.h"

static const char *TAG = "LIDAR_DRV";

// 使用宏定义或配置结构体，增强可维护性
#define LIDAR_UART_PORT      UART_NUM_1
#define LIDAR_RX_BUF_SIZE    (1024)
#define LIDAR_READ_TIMEOUT_MS (20)

/**
 * @brief 激光雷达数据处理任务
 */
static void lidar_data_processing_task(void *pvParameters) 
{
    uint8_t *data = (uint8_t *) malloc(LIDAR_RX_BUF_SIZE);
    if (data == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for UART buffer");
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "Lidar task started on core %d", xPortGetCoreID());

    while (1) {
        // 等待串口数据，设置超时时间，避免任务空转
        int len = uart_read_bytes(LIDAR_UART_PORT, data, LIDAR_RX_BUF_SIZE, pdMS_TO_TICKS(LIDAR_READ_TIMEOUT_MS));
        
        if (len > 0) {
            // 这里可以加入协议帧头校验逻辑
            // 将从雷达串口读到的原始数据，原封不动发给 TCP 客户端
            tcp_server_send(data, len);
        }

        // 这里的 vTaskDelay 在 uart_read_bytes 阻塞模式下通常不需要
        // 除非 uart_read_bytes 的 timeout 为 0
    }

    free(data);
    vTaskDelete(NULL);
}

/**
 * @brief 初始化雷达相关的串口配置
 */
esp_err_t lidar_uart_init(int baudrate, int tx_pin, int rx_pin) 
{
    const uart_config_t uart_config = {
        .baud_rate = baudrate,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT, // 建议使用 DEFAULT 适配不同 ESP32 系列
    };

    ESP_LOGI(TAG, "Initializing UART%d: Baud:%d, TX:%d, RX:%d", LIDAR_UART_PORT, baudrate, tx_pin, rx_pin);

    // 1. 安装驱动
    ESP_ERROR_CHECK(uart_driver_install(LIDAR_UART_PORT, LIDAR_RX_BUF_SIZE * 2, 0, 0, NULL, 0));
    
    // 2. 配置参数
    ESP_ERROR_CHECK(uart_param_config(LIDAR_UART_PORT, &uart_config));
    
    // 3. 设置引脚
    ESP_ERROR_CHECK(uart_set_pin(LIDAR_UART_PORT, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    init_ok = true; // 标记初始化完成
    ESP_LOGI(TAG, "UART%d initialized successfully", LIDAR_UART_PORT);

    return ESP_OK;
}

void lidar_app_task(void) 
{
    // 建议在初始化完成后再创建任务
    xTaskCreatePinnedToCore(lidar_data_processing_task, 
                            "lidar_proc_task", 
                            1024*8, 
                            NULL, 
                            10, 
                            NULL, 
                            1); // 指定核心避免干扰 WiFi/BLE 任务
}