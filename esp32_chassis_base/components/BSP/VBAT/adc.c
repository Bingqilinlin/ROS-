

#include "adc.h"

static const char *TAG = "BATT_MONITOR";



static adc_oneshot_unit_handle_t adc1_handle;
static adc_cali_handle_t cali_handle = NULL;

/**
 * @brief 初始化 ADC 和曲线拟合校准
 */
void battery_adc_init(void) {
    // 1. 初始化单元
    adc_oneshot_unit_init_cfg_t init_config1 = {
        .unit_id = BATT_ADC_UNIT,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &adc1_handle));

    // 2. 配置通道
    adc_oneshot_chan_cfg_t config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, BATT_ADC_CHANNEL, &config));

    // 3. 修正后的曲线拟合方案 (Curve Fitting)
    adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = BATT_ADC_UNIT,
        .chan = BATT_ADC_CHANNEL,
        .atten = ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    
    // 如果返回 ESP_ERR_NOT_SUPPORTED，说明 eFuse 中没有校准值，建议检查硬件校准位
    if (adc_cali_create_scheme_curve_fitting(&cali_config, &cali_handle) == ESP_OK)
    {
        ESP_LOGI(TAG, "ADC 校准初始化成功");

        // 创建测量任务
        // 优先级设为 2 (较低)，堆栈建议 4096 字节
        xTaskCreatePinnedToCore(battery_monitor_task, "batt_task", 4096, NULL, 2, NULL,1);
    }else {
        ESP_LOGE(TAG, "ADC 校准初始化失败！");
    }
}

/**
 * @brief 电压测量任务
 */
void battery_monitor_task(void *pvParameters) {
    while (1) {

        // 延时一分钟
        vTaskDelay(pdMS_TO_TICKS(SAMPLE_INTERVAL_MS)); 
        if(!init_ok) continue; // 如果系统未初始化完成，跳过控制循环

        int adc_raw = 0;
        int voltage_mv = 0;
        uint32_t acc_voltage = 0;

        // 软件滤波：10次采样平均
        for (int i = 0; i < FILTER_ITERATIONS; i++) {
            ESP_ERROR_CHECK(adc_oneshot_read(adc1_handle, BATT_ADC_CHANNEL, &adc_raw));
            // 将原始值转换为校准电压
            if (cali_handle) {
                adc_cali_raw_to_voltage(cali_handle, adc_raw, &voltage_mv);
                acc_voltage += voltage_mv;
            }
            vTaskDelay(pdMS_TO_TICKS(10)); // 采样间隔 10ms
        }

        float avg_mv = (float)acc_voltage / FILTER_ITERATIONS;
        // 计算电池实际电压：毫伏转伏特 * 分压系数
        float battery_v = (avg_mv / 1000.0f) * BATT_DIVIDER_RATIO;

        Send_Data.Sensor_Str.Power_Voltage = battery_v;

        //ESP_LOGI(TAG, "Battery Voltage: %.2f V", battery_v);

      
    }
}
