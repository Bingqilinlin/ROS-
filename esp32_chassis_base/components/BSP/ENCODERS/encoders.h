#ifndef _ENCODERS_H_
#define _ENCODERS_H_

#include "bsp_system.h"

#include "driver/pulse_cnt.h"


#define PCNT_LIMIT      1000  // 硬件计数器阈值


// 编码器结构体：仅保存硬件句柄和软件累加值
typedef struct {
    pcnt_unit_handle_t unit;  // ESP32 PCNT 单元句柄
    int64_t accum_count;      // 软件累加计数值（用于处理硬件溢出）
} encoder_t;

// 声明函数供外部调用
int64_t motor_get_total_count(uint8_t motor_id);
void motor_encoder_init(void);


#endif