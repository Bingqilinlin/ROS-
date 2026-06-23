#ifndef MCPWM_MOTOR_H
#define MCPWM_MOTOR_H

#include "bsp_system.h"
#include "typedefs.h"

// 定义最多支持的电机数量 (例如左右两个轮子)
#define MAX_MOTORS 2   
#define MOTOR_STBY_PIN GPIO_NUM_7

// LEDC PWM 配置参数
#define MOTOR_LEDC_TIMER       LEDC_TIMER_0
#define MOTOR_LEDC_MODE        LEDC_LOW_SPEED_MODE
#define MOTOR_LEDC_DUTY_RES    LEDC_TIMER_10_BIT // 10位分辨率，占空比范围 0-1023
#define MOTOR_LEDC_FREQ_HZ     20000              // PWM 频率 5kHz，适合 TB6612
#define DEAD_ZONE_PCT          10                // 死区补偿百分比，15% 以下的速度将被映射到一个最小有效值
// 根据你的测试，先暂定都是 80，后续可以单独微调
#define MOTOR_DEADZONE  80  

// 用于保存每个电机配置的结构体
typedef struct {
    int in1_pin;
    int in2_pin;
    ledc_channel_t pwm_channel;
    bool is_initialized;
} motor_config_t;




void motor_init(void);
void motor_drive(int motor_id, int speed_percent); // speed_percent: -100 to 100
void motor_control_task(void *arg);


#endif // MCPWM_MOTOR_H