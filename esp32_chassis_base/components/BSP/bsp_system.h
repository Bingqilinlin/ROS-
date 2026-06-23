#ifndef __BSP_SYSTEM_H_
#define __BSP_SYSTEM_H_


#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"


#include "esp_log.h"
#include "esp_system.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/i2c.h"//IIC API库
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_timer.h"

#include "lwip/sockets.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_netif.h"
#include "lwip/err.h"
#include "lwip/sys.h"

#include "ultrasonic.h"

#include <stdio.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdbool.h>
#include <unistd.h>




#define FRAME_HEADER       0xAA          // 帧头（根据你的协议自行修改）
#define FRAME_TAIL         0x55          // 帧尾（根据你的协议自行修改）
#define RECEIVE_DATA_SIZE       11            // ros接收：11字节
#define SEND_DATA_SIZE          24            // ros发送：24字节

////////////////////////////电机相关定义////////////////////////////
#define MOTOR_1_in1_pin GPIO_NUM_38
#define MOTOR_1_in2_pin GPIO_NUM_39
#define MOTOR_1_pwm_pin GPIO_NUM_47
#define MOTOR_1_MA_PIN  GPIO_NUM_9
#define MOTOR_1_MB_PIN  GPIO_NUM_10

#define MOTOR_2_in1_pin GPIO_NUM_40
#define MOTOR_2_in2_pin GPIO_NUM_41
#define MOTOR_2_pwm_pin GPIO_NUM_48
#define MOTOR_2_MB_PIN  GPIO_NUM_11
#define MOTOR_2_MA_PIN  GPIO_NUM_12
///////////////////////////////////////////////////////////////////

////////////////////////////蜂鸣器////////////////////////////
#define BUZZER_GPIO    GPIO_NUM_15   // 有源蜂鸣器
///////////////////////////////////////////////////////////////////



#include "led.h"             //LED灯
#include "adc.h"             //电池电压监测
#include "chao.h"            //超声波
#include "PidController.h"   //PID控制算法
#include "McpwmMotor.h"      //电机驱动
#include "encoders.h"        //霍尔编码器
#include "Kinematic.h"       //运动学正逆解
#include "wifi_sta.h"       //WiFi管理
#include "tcp.h"           //TCP客户端
#include "ano_udp.h"       //ANO协议UDP通信（PID调试）
#include "i2c.h"           //IIC通信
#include "imu.h"           //MPU6050 IMU



extern bool init_ok; // 初始化完成标志位


//extern const ultrasonic_sensor_t sensor; //超声波传感器定义



#endif