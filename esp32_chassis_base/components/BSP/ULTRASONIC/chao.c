#include "chao.h"

static const char *TAG = "ALERT";

const ultrasonic_sensor_t sensor = {
    .trigger_pin = GPIO_NUM_1,
    .echo_pin = GPIO_NUM_2
};


void chao_init()
{
    ultrasonic_init(&sensor);
}

uint32_t get_distance_cm(void)
{
    uint32_t distance = 0;
    esp_err_t ret = ultrasonic_measure_cm(&sensor, 400, &distance);

    if (ret == ESP_OK) {    
        return distance;
    } else if (ret == ESP_ERR_ULTRASONIC_PING_TIMEOUT) {
        ESP_LOGW("ULTRASONIC", "设备无响应（超时）");
    } else if (ret == ESP_ERR_ULTRASONIC_ECHO_TIMEOUT) {
        ESP_LOGW("ULTRASONIC", "距离超出范围或回波丢失");
    } else if (ret == ESP_ERR_ULTRASONIC_PING) {
        ESP_LOGW("ULTRASONIC", "上一次测量未结束");
    } else {
        ESP_LOGE("ULTRASONIC", "未知错误: %s", esp_err_to_name(ret));
    }
    return 0;
}

void buzzer_init(void)
{
    gpio_config_t buzzer_cfg = {
        .intr_type    = GPIO_INTR_DISABLE,
        .mode         = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << BUZZER_GPIO),
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
    };
    gpio_config(&buzzer_cfg);
    gpio_set_level(BUZZER_GPIO, 0);
    ESP_LOGI(TAG, "蜂鸣器初始化完成，GPIO %d", BUZZER_GPIO);
}

void alert_task(void *pvParameters)
{
    TickType_t last_wake = xTaskGetTickCount();
    bool red_on = false;

    while (1) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(100));  // 10Hz

        if (!init_ok) continue;

        uint32_t dist = get_distance_cm();
        if (dist == 0) {
            // 超声波读取失败，关闭 LED 和蜂鸣器
            ws2812_set_color(0, 0, 0);
            gpio_set_level(BUZZER_GPIO, 0);
            continue;
        }

        if (dist > 50) {
            // 安全距离：绿灯
            ws2812_set_color(0, 255, 0);
            gpio_set_level(BUZZER_GPIO, 0);
            printf("距离: %d cm - 安全\n", dist);
        } else if (dist >= 20) {
            // 警告距离：黄灯
            ws2812_set_color(255, 255, 0);
            gpio_set_level(BUZZER_GPIO, 0);
            printf("距离: %d cm - 警告\n", dist);
        } else {
            // 危险距离：红灯频闪 + 蜂鸣器
            red_on = !red_on;
            ws2812_set_color(red_on ? 255 : 0, 0, 0);
            gpio_set_level(BUZZER_GPIO, 1);
            printf("距离: %d cm - 危险！\n", dist);
        }
    }
}