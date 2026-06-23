#ifndef _IIC_H_
#define _IIC_H_



#include "bsp_system.h"


#define I2C_MASTER_SCL_IO        14      					//IIC时钟线GPIO端口号 1  
#define I2C_MASTER_SDA_IO        13      					//IIC数据线GPIO端口号 2   
#define I2C_MASTER_NUM           0      					//IIC端口号(0或1)
#define I2C_MASTER_FREQ_HZ       400000 					//IIC速率
#define I2C_MASTER_TX_BUF_SIZE   0      					//IIC发送缓冲区
#define I2C_MASTER_RX_BUF_SIZE   0      					//IIC接收缓冲区
#define I2C_MASTER_TIMEOUT_MS    1000 / portTICK_PERIOD_MS	//IIC超时时间

//声明函数，只有在这里声明的函数才能被外部调用
void IIC_init(void);
int iic_read(i2c_port_t i2c_num, uint8_t device_address,uint8_t reg_address,uint8_t* read_buffer, size_t read_size);//IIC读数据
int iic_write(i2c_port_t i2c_num, uint8_t device_address,uint8_t reg_address,uint8_t write_buffer); //IIC写数据



#endif // _IIC_H_