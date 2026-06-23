#ifndef KINEMATIC_H
#define KINEMATIC_H

#include "bsp_system.h"
#include "typedefs.h"


#define _WHEEL_DISTANCE 140 //轮距，单位mm


/**
 * 1.运动学正逆解（两个轮子的速度 -》 当前实时的角速度和线速度 / 
 *            目标角速度和线速度 -》 两个轮子的实时速度）
 */

//运动学正解
void kinematic_forward(float left_speed ,
                       float right_speed , 
                       float *out_linear_speed , 
                       float *out_angular_speed);
//运动学逆解
void kinematic_inverse(float linear_speed,
                       float angular_speed , 
                       float *out_left_speed , 
                       float *out_right_speed);
//更新电机速度和编码器数据
void update_motor_speed(moto_param_t param[2], 
                        uint64_t current_time, 
                        int64_t left_ticks, 
                        int64_t right_ticks);
//获取电机速度
int16_t get_motor_speed(moto_param_t* param);


/*
里程器函数
*/
void update_odom(uint16_t dt);
//odom_t get_odom();
void TransAngleInPi(float angle , float *out_angle);

/**
 * 初始化小车整体PID控制器（级联PID外环）
 */
void car_pid_init(void);

#endif