#ifndef _IMU_H_
#define _IMU_H_

#include "bsp_system.h"
#include "i2c.h"


#define MPU6050_SENSOR_ADDR                 0x68        //MPU6050传感器地址
#define MPU6050_WHO_AM_I_REG_ADDR           0x75        //MPU6050传感器寄存器地址，通过读取这个地址来验证连接是否正常


void mpu6050_Init(void);//MPU6050传感器初始化
void mpu6050_read_data(void);//读取mpu6050原始6轴数据
esp_err_t mpu6050_calibrate(uint16_t sample_count);//零偏校准




#endif // _IMU_H_