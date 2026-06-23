#ifndef _ADC_H_
#define _ADC_H_

#include "bsp_system.h"
#include "typedefs.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

// --- 硬件与计算参数 ---
#define BATT_ADC_UNIT           ADC_UNIT_1
#define BATT_ADC_CHANNEL        ADC_CHANNEL_2   // GPIO 3
#define BATT_DIVIDER_RATIO      2.62f           // (162K + 100K) / 100K
#define ADC_ATTEN               ADC_ATTEN_DB_12 // ESP32-S3 建议 12dB 测量至 3.1V 附近

// --- 采样策略 ---
#define SAMPLE_INTERVAL_MS      60000           // 一分钟采样一次
#define FILTER_ITERATIONS       10              // 每次测量内部采样 10 次做平均滤波



void battery_adc_init(void);
void battery_monitor_task(void *pvParameters);

#endif // _ADC_H_