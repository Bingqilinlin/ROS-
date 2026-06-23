#include "led_strip.h"
#include "led.h"

static const char *TAG = "WS2812_APP";

// 定义灯带句柄
static led_strip_handle_t led_strip;

/**
 * @brief 初始化 WS2812
 */
void ws2812_init(void)
{
    /* 1. LED 灯带配置 */
    led_strip_config_t strip_config = {
        .strip_gpio_num = 16,             // 你的 GPIO 引脚
        .max_leds = 1,                    // 灯珠数量
        .led_model = LED_MODEL_WS2812,    // LED 型号
        .flags.invert_out = false,        // 是否反相输出
    };

    /* 2. RMT 传输后端配置 */
    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,   // 默认时钟
        .resolution_hz = 10 * 1000 * 1000, // 10MHz 分辨率
        .flags.with_dma = false,          // 数量少不需要 DMA
    };

    /* 3. 创建灯带对象 */
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));

    /* 4. 清除状态（关灯） */
    led_strip_clear(led_strip);

    ESP_LOGI(TAG, "WS2812 官方组件初始化成功");
}

/**
 * @brief 设置颜色并立即刷新
 */
void ws2812_set_color(uint8_t r, uint8_t g, uint8_t b)
{
    // 1. 安全检查：句柄是否有效
    if (led_strip == NULL) {
        ESP_LOGE("LED", "错误：灯带句柄尚未初始化！");
        return;
    }

    // 2. 这里的索引一定要小于初始化时的 max_leds
    uint32_t index = 0; 
    
    esp_err_t err = led_strip_set_pixel(led_strip, index, r, g, b);
    if (err != ESP_OK) {
        ESP_LOGE("LED", "set_pixel 失败: %s (可能索引越界)", esp_err_to_name(err));
        return;
    }

    // 将设置推送到硬件刷新
    ESP_ERROR_CHECK(led_strip_refresh(led_strip));
}