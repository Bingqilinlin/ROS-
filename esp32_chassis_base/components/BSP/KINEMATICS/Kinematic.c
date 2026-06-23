#include "Kinematic.h"

uint64_t last_update_time = 0; //上次更新电机速度的时间，用于计算速度。
moto_param_t motor[2] = {0}; // 电机参数数组，包含每个电机的PID控制器实例

// 小车整体速度PID控制器（级联PID外环）
PIDController car_linear_pid = {0};
PIDController car_angular_pid = {0};
float car_linear_speed = 0.0f;   // 当前线速度 mm/s
float car_angular_speed = 0.0f;  // 当前角速度 rad/s


void car_pid_init(void)
{
    // 线速度PID初始化（参数需根据实际调试调整）
    update_pid(&car_linear_pid, 0.5f, 0.00f, 0.0f, 0.0f);
    set_out_limit(&car_linear_pid, 2000, -0);

    // 角速度PID初始化
    update_pid(&car_angular_pid, 0.3f, 0.00f, 0.0f, 0.0f);
    set_out_limit(&car_angular_pid, 1.0f, -1.0f);
}


void kinematic_forward(float left_speed ,
                       float right_speed , 
                       float *out_linear_speed , 
                       float *out_angular_speed)
{
    *out_linear_speed = (left_speed + right_speed) /2.0f;  //线速度等于两轮速度的平均值
    *out_angular_speed = (right_speed - left_speed) / _WHEEL_DISTANCE;  //角速度等于两轮速度差除以轮距
}
void kinematic_inverse(float linear_speed,
                       float angular_speed , 
                       float *out_left_speed , 
                       float *out_right_speed)
{
    *out_left_speed = linear_speed - angular_speed * _WHEEL_DISTANCE / 2.0f;  //左轮速度等于线速度减去角速度乘以轮距的一半
    *out_right_speed = linear_speed + angular_speed *_WHEEL_DISTANCE / 2.0f;  //右轮速度等于线速度加上角速度乘以轮距的一半
}

// 修正函数声明：接收结构体数组（而非指针数组）传入时间为ms ，速度单位mm/s
void update_motor_speed(moto_param_t param[2], 
                        uint64_t current_time, 
                        int64_t left_ticks, 
                        int64_t right_ticks)
{
    int16_t delta_ticks[2] = {0,0};  // 储存左右轮的增量脉冲数

    // 避免除0错误（关键！dt为0时直接返回）单位是ms
    int64_t dt = current_time - last_update_time;
    if (dt <= 0) {
        return;
    }

    delta_ticks[0] = left_ticks - param[0].last_encoder_count;  // 左轮增量
    delta_ticks[1] = right_ticks - param[1].last_encoder_count; // 右轮增量

    
     // 计算速度：(脉冲增量 * 周长系数) / 时间增量  速度：mm/s
    param[0].motor_speed = (delta_ticks[0] * 0.137f) / (dt / 1000.0f);
    param[1].motor_speed = (delta_ticks[1] * 0.137f) / (dt / 1000.0f);

    // 更新编码器计数
    param[0].last_encoder_count = left_ticks;
    param[1].last_encoder_count = right_ticks;
    last_update_time = current_time;  // 更新上次更新时间
}

//速度单位mm/s
int16_t get_motor_speed(moto_param_t* param)
{
    return param->motor_speed;
}

