
#include "imu.h"

// 原始数据偏移量
static struct {
    int32_t ax, ay, az;
    int32_t gx, gy, gz;
} offset_raw = {0};

static const char *TAG = "MPU6050_APP";


static uint8_t data_rd[14] = {0}; // 用于读取原始数据的缓冲区
static float mpu6050_temp = 0; // 温度数据
static bool is_calibrated = false;     // 校准完成标志

int mpu6050_test(void)
{
    uint8_t test[1] = {0};
    if( iic_read(I2C_MASTER_NUM , MPU6050_SENSOR_ADDR , 0x75 , test , 1) == ESP_OK )
    {
         printf("寄存器读取成功\n");
    }
    //0x75寄存器的值与传感器地址对比一致则是成功连接，反之就是未连接
	if(test[0] == MPU6050_SENSOR_ADDR) {
		printf("MPU6050传感器连接 成功\n");
		return ESP_OK;
	}else{
		printf("MPU6050传感器连接 失败\n");
		return ESP_FAIL;
	}

}



/**
 * @brief 零偏校准函数
 * @param sample_count 采样次数，建议 200-500
 */
esp_err_t mpu6050_calibrate(uint16_t sample_count) 
{
    ESP_LOGI(TAG, "开始校准，请保持传感器静止...");
    
    int32_t sax = 0, say = 0, saz = 0;
    int32_t sgx = 0, sgy = 0, sgz = 0;

    for (int i = 0; i < sample_count; i++) 
    {
        if(iic_read(I2C_MASTER_NUM , MPU6050_SENSOR_ADDR ,0x3B ,data_rd , 14) == ESP_OK)
        {
            // 加速度三轴数据累加
            sax += data_rd[0] << 8 | data_rd[1];   // ax
            say += data_rd[2] << 8 | data_rd[3];   // ay
            saz += data_rd[4] << 8 | data_rd[5];   // az
            // 陀螺仪三轴数据累加
            sgx += data_rd[8] << 8 | data_rd[9];   // gx
            sgy += data_rd[10] << 8 | data_rd[11]; // gyz
            sgz += data_rd[12] << 8 | data_rd[13]; // gz
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }

    // 计算平均值 = 总采样值 / 采样次数，得到静态零偏偏移量
    offset_raw.ax = sax / sample_count;
    offset_raw.ay = say / sample_count;
    // 假设 Z 轴朝上且量程为 +-4g (8192 LSB/g)，需减去重力常数
    offset_raw.az = (saz / sample_count) - 8192; 

    // 陀螺仪零偏
    offset_raw.gx = sgx / sample_count;
    offset_raw.gy = sgy / sample_count;
    offset_raw.gz = sgz / sample_count;

    is_calibrated = true;
    ESP_LOGI(TAG, "校准完成! AccZ_Offset: %ld", offset_raw.az);
    return ESP_OK;
}

void mpu6050_read_data()
{
    
    if(iic_read(I2C_MASTER_NUM , MPU6050_SENSOR_ADDR ,0x3B ,data_rd , 14) == ESP_OK)
    {
        // 1. 获取库提供的原始值
        int16_t ax = (int16_t)((data_rd[0] << 8) | data_rd[1]);
        int16_t ay = (int16_t)((data_rd[2] << 8) | data_rd[3]);
        int16_t az = (int16_t)((data_rd[4] << 8) | data_rd[5]);
        
        int16_t temp = (data_rd[6] << 8 | data_rd[7]); // 温度数据

        int16_t gx = (int16_t)((data_rd[8] << 8) | data_rd[9]);
        int16_t gy = (int16_t)((data_rd[10] << 8) | data_rd[11]);
        int16_t gz = (int16_t)((data_rd[12] << 8) | data_rd[13]);

        // 2. 减去校准偏移
        Send_Data.Sensor_Str.Accelerometer.X_data = ax - offset_raw.ax;
        Send_Data.Sensor_Str.Accelerometer.Y_data = ay - offset_raw.ay;
        Send_Data.Sensor_Str.Accelerometer.Z_data = az - offset_raw.az;
        
        Send_Data.Sensor_Str.Gyroscope.X_data = gx - offset_raw.gx;
        Send_Data.Sensor_Str.Gyroscope.Y_data = gy - offset_raw.gy;
        Send_Data.Sensor_Str.Gyroscope.Z_data = gz - offset_raw.gz;

        mpu6050_temp = (float)(temp - 521) / 340.0 + 35; // 温度AD值换算为摄氏度
    }
}

void mpu6050_data_task(void *pvParameters) 
{
    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t frequency = 20;// 10ms周期执行，50Hz采样频率

     // 等待校准完成
    while (1) 
    {
        vTaskDelayUntil(&last_wake_time, frequency);
        if (is_calibrated && init_ok) 
        {
            mpu6050_read_data();
        }
    }
}

void mpu6050_Init()
{
    printf("********************MPU6050初始化开始********************\n");
    if(mpu6050_test() == ESP_OK) 
    {
        if(iic_write(I2C_MASTER_NUM,MPU6050_SENSOR_ADDR,0x6B,0x80) == ESP_OK) printf("1.复位MPU6050\n");
		vTaskDelay(100 / portTICK_PERIOD_MS);//等待100ms
		if(iic_write(I2C_MASTER_NUM,MPU6050_SENSOR_ADDR,0x6B,0x01) == ESP_OK) printf("2.唤醒MPU6050,并选择陀螺仪x轴PLL为时钟源\n");
		if(iic_write(I2C_MASTER_NUM,MPU6050_SENSOR_ADDR,0x38,0x00) == ESP_OK) printf("3.禁止中断\n");
		if(iic_write(I2C_MASTER_NUM,MPU6050_SENSOR_ADDR,0x1B,0x08) == ESP_OK) printf("4.设置陀螺仪量程+-500度/秒\n");
		if(iic_write(I2C_MASTER_NUM,MPU6050_SENSOR_ADDR,0x1C,0x08) == ESP_OK) printf("5.加速度满量程+-4g  (最低分辨率 = 2^15/4g = 8196LSB/g)\n");
		if(iic_write(I2C_MASTER_NUM,MPU6050_SENSOR_ADDR,0x1A,0x04) == ESP_OK) printf("6.设置陀螺的输出为1KHZ,DLPF=20HZ\n");
		if(iic_write(I2C_MASTER_NUM,MPU6050_SENSOR_ADDR,0x19,0x00) == ESP_OK) printf("7.采样分频(采样频率 = 陀螺仪输出频率 / (1+DIV), 采样频率1000hz)\n");
		if(iic_write(I2C_MASTER_NUM,MPU6050_SENSOR_ADDR,0x37,0x02) == ESP_OK) printf("8.MPU 可直接访问MPU6050辅助12C\n");
        mpu6050_calibrate(500); // 校准，采样500次
        xTaskCreatePinnedToCore(mpu6050_data_task, "mpu6050_data_task", 1024 * 5, NULL, 3, NULL, 1);
    }
    printf("********************MPU6050初始化完成********************\n");

}