#ifndef _TYPEDFS_H_
#define _TYPEDFS_H_


typedef struct 
{
    int16_t X_data;
    int16_t Y_data;
    int16_t Z_data;
}Mpu6050_Data;

typedef struct _SEND_DATA_
{
    unsigned char buffer[SEND_DATA_SIZE]; // 原始发送帧缓存
            
    struct  _Sensor_Str_
    {
        unsigned char Frame_Header;   //1字节帧头
        int16_t X_speed;              //2字节X轴速度（mm/s）
        int16_t Y_speed;              //2字节Y轴速度（mm/s）
        int16_t Z_speed;              //2字节Z轴速度（mm/s）
        int16_t Power_Voltage;        //2字节电源电压（mV）
        Mpu6050_Data Accelerometer;    //6字节加速度数据（3轴，每轴2字节）
        Mpu6050_Data Gyroscope;       //6字节陀螺仪数据（3轴，每轴2字节）
        unsigned char Frame_Tail;     //1字节帧尾
    } Sensor_Str;

} SEND_DATA;

// 接收数据结构体
typedef struct _RECEIVE_DATA_
{
    uint8_t buffer[RECEIVE_DATA_SIZE];        // 原始接收帧缓存

    // 速度控制解析结构体
    struct
    {
        uint8_t Frame_Header;            // 帧头
        float X_speed;                   // X轴速度（解析后）
        float Y_speed;                   // Y轴速度（解析后）
        float Z_speed;                   // Z轴速度（解析后）
        uint8_t Frame_Tail;              // 帧尾
    } Control_Str;
} RECEIVE_DATA;



typedef struct {
    //pid参数
    float Kp;            // 比例增益
    float Ki;            // 积分增益
    float Kd;            // 微分增益
    float out_max;        // 输出上限
    float out_min;        // 输出下限
    float integral_up;   // 错误积分累计上限（Ki项上限）
    //pid计算中间值
    float target;        // 目标值
    float error;         // 当前误差
    float error_sum;     // 误差积分
    float derror;        // 误差微分
    float prev_error;    // 上一次误差
    
    float k_ff;           // 前馈增益
} PIDController;

typedef struct {
    float per_pulse_distance;   //每个脉冲对应的距离
    float motor_speed;          //电机速度
    int64_t last_encoder_count;   //上次编码器计数
    PIDController pid;          // PID控制器实例
} moto_param_t;   //电机

extern moto_param_t motor[2]; // 电机参数数组，包含每个电机的PID控制器实例
extern volatile SEND_DATA Send_Data;       // 全局发送数据实例
extern volatile RECEIVE_DATA Receive_Data; // 全局接收数据实例

// 小车整体速度PID控制器（级联PID架构的外环）
extern PIDController car_linear_pid;   // 线速度PID
extern PIDController car_angular_pid;  // 角速度PID
extern float car_linear_speed;         // 当前小车线速度 mm/s
extern float car_angular_speed;        // 当前小车角速度 rad/s
extern float out_left_speed;
extern float out_right_speed;

#endif