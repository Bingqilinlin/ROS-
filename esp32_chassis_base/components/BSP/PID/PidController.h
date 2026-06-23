#ifndef PID_CONTROLLER_H
#define PID_CONTROLLER_H

#include "bsp_system.h"
#include "typedefs.h"



float update(PIDController* pid, float current);                   //计算pid结果
void update_target(PIDController* pid, float target);              //更新目标值
void update_pid(PIDController* pid, float Kp, float Ki, float Kd , float ff_k); //更新PID参数
void reset(PIDController* pid);                                  //重置PID控制器
void set_out_limit(PIDController* pid, float max, float min);    //输出限幅，防止过大导致系统不稳定

#endif