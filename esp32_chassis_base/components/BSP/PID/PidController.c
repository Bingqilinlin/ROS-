#include "PidController.h"

float update(PIDController *pid , float current)
{
    float ff_output = 0.0f;

    // 1. 计算前馈 (基于目标速度)
    if (pid->target > 0.01f) {
        ff_output = pid->k_ff * pid->target + 8;
    } else if (pid->target < -0.01f) {
        ff_output = pid->k_ff * pid->target - 8;
    } else {
        ff_output = 0.0f; // 目标速度为0，前馈直接闭合
    }

    pid->error = pid->target - current;  // 记录真实的误差
    
    // 2. 积分计算与限幅
    pid->error_sum += pid->error;        
    if(pid->error_sum > pid->integral_up) pid->error_sum = pid->integral_up;
    if(pid->error_sum < -1*pid->integral_up) pid->error_sum = -1*pid->integral_up;
    
    pid->derror = pid->error - pid->prev_error; // 正常计算微分
    pid->prev_error = pid->error; // 保存当前误差供下一次使用

    float pid_output = pid->Kp * pid->error + pid->Ki * pid->error_sum + pid->Kd * pid->derror; 
    
    float output = pid_output + ff_output; 
    
    // 4. 输出限幅
    if(output > pid->out_max) output = pid->out_max;
    if(output < pid->out_min) output = pid->out_min;
    
    return output; 
}

void update_target(PIDController* pid, float target)
{
    pid->target = target;
}

void update_pid(PIDController* pid, float Kp, float Ki, float Kd , float ff_k)
{
    pid->Kp = Kp;
    pid->Ki = Ki;
    pid->Kd = Kd;
    pid->k_ff = ff_k;
    pid->error_sum = 0; // 更新PID参数时重置积分项，防止旧的积分值影响新的控制效果
    pid->prev_error = 0; // 同时重置上一次误差，确保微分项从0开始计算
    pid->integral_up = 1000; // 可以根据实际情况调整积分上限，防止积分过大导致系统不稳定
}

void reset(PIDController* pid)
{
    pid->target = 0;
    pid->error = 0;
    pid->error_sum = 0;
    pid->derror = 0;
    pid->prev_error = 0;

    pid->Kp = 0;
    pid->Ki = 0;
    pid->Kd = 0;
    pid->out_max = 0;
    pid->out_min = 0;
    pid->integral_up = 1000;
}

void set_out_limit(PIDController* pid, float max, float min)
{
    pid->out_max = max;
    pid->out_min = min;
}

