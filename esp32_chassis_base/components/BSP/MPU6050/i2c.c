
#include "i2c.h"


#define I2C_TRANS_BUF_MINIMUM_SIZE     (sizeof(i2c_cmd_desc_t) + \
                                        sizeof(i2c_cmd_link_t) * 8) 



void Error_print(esp_err_t err,int type){ 									//IIC队列错误信息汉化
	if(err == ESP_OK) 					printf("成功\n");

	if(err == ESP_FAIL){
		if(type == 0) 					printf("安装错误\n");						//初始化部分
		if(type == 1) 					printf("堆上不再剩下内存\n");					//队列部分
		if(type == 2) 					printf("发送命令错误，从属服务器尚未确认传输\n");	//发送部分
	}
	if(err == ESP_ERR_INVALID_ARG) 		printf("参数错误\n");
	if(err == ESP_ERR_NO_MEM) 			printf("用于创建的静态缓冲区太小cmd_handler\n");
	if(err == ESP_ERR_INVALID_STATE) 	printf("驱动程序未安装或未处于主模式\n");
	if(err == ESP_ERR_TIMEOUT) 			printf("操作超时，因为总线繁忙\n");
}

void IIC_init(void)
{
    printf("*****************IIC初始化*****************\n");
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,              //主机模式
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,  //内部上拉
        .scl_pullup_en = GPIO_PULLUP_ENABLE,  
        .master.clk_speed = I2C_MASTER_FREQ_HZ, //时钟频率,快速模式:400kHz
    };

    //配置I2C总线
	if(i2c_param_config(I2C_MASTER_NUM, &conf) == ESP_OK)printf("IIC总线配置成功\n");
	else printf("IIC总线配置失败\n");

    //安装I2C驱动
    if(i2c_driver_install(I2C_MASTER_NUM,
                          conf.mode, 
                          I2C_MASTER_RX_BUF_SIZE, 
                          I2C_MASTER_TX_BUF_SIZE, 
                          0) == ESP_OK ) printf("IIC驱动安装成功\n");
    else printf("IIC驱动安装失败\n");
}


int iic_read(i2c_port_t i2c_num, 
              uint8_t device_address, 
              uint8_t reg_address, 
              uint8_t *read_buffer, 
              size_t read_size)
{
    //起始 → 设备地址+写 → ACK → 寄存器地址 → ACK → 重复起始
    //→ 设备地址+读 → ACK → 读数据 → NACK → 停止
    // 改用动态创建，不需要传入 buffer
    i2c_cmd_handle_t handle = i2c_cmd_link_create();
    assert(handle != NULL);

    //开始信号S
    if(i2c_master_start(handle)!=ESP_OK) goto esp_fail;
    //发送从机地址和写标志位，启用ACK信号
    if(i2c_master_write_byte(handle, device_address << 1 | I2C_MASTER_WRITE,true)!=ESP_OK) goto esp_fail;
    //从机寄存器地址，启用ACK信号
    if(i2c_master_write_byte(handle, reg_address,true)!=ESP_OK) goto esp_fail;
    //开始信号S
    if(i2c_master_start(handle)!=ESP_OK) goto esp_fail;
    //从机地址和读标志位，启用ACK信号
    if(i2c_master_write_byte(handle, device_address << 1 | I2C_MASTER_READ,true)!=ESP_OK) goto esp_fail;
    //从reg_address寄存器地址开始，往后的read_size位读取到read_buffer，最后一个字节检查从机NACK非应答
    if(i2c_master_read(handle, read_buffer, read_size, I2C_MASTER_LAST_NACK)!=ESP_OK) goto esp_fail;
    //停止信号P
    if(i2c_master_stop(handle)!=ESP_OK) goto esp_fail;
    //发送队列
    if(i2c_master_cmd_begin(i2c_num, handle, I2C_MASTER_TIMEOUT_MS)!=ESP_OK) goto esp_fail;
    //删除命令队列(句柄)
    i2c_cmd_link_delete(handle);
    return ESP_OK;

    esp_fail:
    // 记得用普通的 delete，而不是 static 版本
    i2c_cmd_link_delete(handle);
    return ESP_FAIL;
}

int iic_write(i2c_port_t i2c_num, uint8_t device_address,uint8_t reg_address,uint8_t write_buffer)
{
    //起始 → 设备地址+写 → ACK → 寄存器地址 → ACK → 数据 → ACK → 停止

	//创建命令队列(句柄)
    i2c_cmd_handle_t handle = i2c_cmd_link_create();
    //开始信号S
    if(i2c_master_start(handle)!=ESP_OK) return ESP_FAIL;
    //发送从机地址和写标志位，启用ACK信号
    if(i2c_master_write_byte(handle, device_address << 1 | I2C_MASTER_WRITE,true)!=ESP_OK) return ESP_FAIL;
    //从机寄存器地址，启用ACK信号
    if(i2c_master_write_byte(handle, reg_address,true)!=ESP_OK) return ESP_FAIL;
    //写入到reg_address寄存器的数据，启用ACK信号
    if(i2c_master_write_byte(handle, write_buffer,true)!=ESP_OK) return ESP_FAIL;
    //停止信号P
    if(i2c_master_stop(handle)!=ESP_OK) return ESP_FAIL;
    //发送队列
    if(i2c_master_cmd_begin(i2c_num, handle, I2C_MASTER_TIMEOUT_MS)!=ESP_OK) return ESP_FAIL;
    //删除命令队列(句柄)
    i2c_cmd_link_delete(handle);
    return ESP_OK;
}