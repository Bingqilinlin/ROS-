/*
#include "bsp_system.h"

bool init_ok = false; // 初始化成功后置1全部任务才会开始运行

void app_main(void)
{
    static const char *TAG = "motor_speed";
    motor_init(); // 初始化电机驱动和控制任务

    // 假设系统 Tick 是 1000Hz (1ms一个tick)
    // 如果你要 25Hz 的控制频率（40ms更新一次），这里应该设为 40
    const TickType_t ctrl_period = 40; 
    TickType_t xLastWakeTime = xTaskGetTickCount();

    // 从占空比 100 开始，每次加 100，直到 1000
    for (int duty = 100; duty <= 1000; duty += 100)
    {
        ESP_LOGI(TAG, "----------------------------------------");
        ESP_LOGI(TAG, "开始测试占空比: %d", duty);
        
        // 1. 设置当前占空比
        motor_drive(0, duty); // 根据你的驱动接口，可能需要同时设置两个轮子，这里保留你原有的单通道或双通道逻辑
        motor_drive(1, duty);
        // 变量初始化，用于计算15秒内的平均速度
        double left_speed_sum = 0;
        double right_speed_sum = 0;
        uint32_t sample_count = 0;

        // 获取当前时间（毫秒），用于控制15秒的测试结束
        int64_t start_time_ms = esp_timer_get_time() / 1000;
        int64_t current_time_ms = start_time_ms;

        // 2. 持续记录 15 秒 (15000 毫秒)
        while ((current_time_ms - start_time_ms) < 10000)
        {
            vTaskDelayUntil(&xLastWakeTime, ctrl_period); // 固定频率周期执行
            
            current_time_ms = esp_timer_get_time() / 1000.0f;
            
            // 更新电机速度和编码器数据
            update_motor_speed(motor, 
                               (float)current_time_ms, 
                               motor_get_total_count(0), 
                               motor_get_total_count(1));
            
            // 累加两轮速度
            left_speed_sum += motor[0].motor_speed;
            right_speed_sum += motor[1].motor_speed;
            sample_count++;

            //ESP_LOGI(TAG, "[记录中] 左轮速度: %.2f  右轮速度: %.2f", motor[0].motor_speed, motor[1].motor_speed);
        }

        // 3. 计算并打印 15 秒内的平均速度
        if (sample_count > 0) {
            float left_avg = left_speed_sum / sample_count;
            float right_avg = right_speed_sum / sample_count;
            ESP_LOGI(TAG, "=== 占空比 %d 测试结束 ===", duty);
            ESP_LOGI(TAG, "样本数: %lu, 左轮平均速度: %.2f, 右轮平均速度: %.2f", sample_count, left_avg, right_avg);
        }

        // 4. 休息 10 秒 (10000 毫秒)
        ESP_LOGI(TAG, "进入10秒休息时间...");
        motor_drive(0, 0); // 休息时建议将电机占空比清零，让电机停下来
        motor_drive(1, 0); // 同样处理右轮
        
        // 可以直接用 vTaskDelay 挂起 10 秒，顺便刷新一下 xLastWakeTime 避免下次循环时间追赶
        vTaskDelay(pdMS_TO_TICKS(10000)); 
        xLastWakeTime = xTaskGetTickCount(); 
    }

    ESP_LOGI(TAG, "所有占空比测试完毕！电机已停止。");
    while(1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000)); // 测试完成后进入空循环
    }
}

#include "bsp_system.h"
bool init_ok = false;//初始化成功后置1全部任务才会开始运行
void app_main(void)
{
    static const char *TAG = "motor_speed";


    motor_init(); // 初始化电机驱动和控制任务

    

    //float target_angular_speed = 0.1f; // 目标角速度，单位rad/s
    //float target_linear_speed = 100.0f; // 目标线速度，单位mm/s
    //ESP_LOGI("目标速度", "线速度: %f mm/s, 角速度: %f rad/s", target_linear_speed, target_angular_speed);
   // float out_left_speed = 0.0f;
   // float out_right_speed = 0.0f;
   // kinematic_inverse(target_linear_speed, target_angular_speed, &out_left_speed, &out_right_speed); // 计算目标左右轮速度
   // ESP_LOGI(TAG, "左轮实时速度: %f, 右轮实时速度: %f", out_left_speed, out_right_speed);
    //update_target(&motor[0].pid, out_left_speed); // 设置PID目标速度
    //update_target(&motor[1].pid, out_right_speed); // 设置PID目标速度
    //update_target(&motor[0].pid, 100); // 单位mm/s，设置目标速度为100mm/s
    //update_target(&motor[1].pid, 100); // 单位mm/s，设置目标速度为100mm/s
    //ESP_LOGI(TAG, "左轮目标速度 %f mm/s, 右轮目标速度 %f mm/s", motor[0].pid.target, motor[1].pid.target);
    
    motor_drive(0, 100); // 给 50% 的占空比
    //motor_drive(1, 90);

    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t frequency = 25; // 25Hz 控制频率，每40ms更新一次电机控制
    while(1)
    {
        
        vTaskDelayUntil(&xLastWakeTime, frequency); // 25Hz周期执行
        update_motor_speed(motor, 
                           esp_timer_get_time() / 1000.0f, //单位毫秒
                           motor_get_total_count(0), 
                           motor_get_total_count(1)); // 更新电机速度和编码器数据
        
        //motor_drive(0, update( &motor[0].pid,get_motor_speed(&motor[0]) ) ); // 将当前速度传入 PID 控制器，计算输出并驱动电机
        //motor_drive(1, update( &motor[1].pid,get_motor_speed(&motor[1]) ) ); // 将当前速度传入 PID 控制器，计算输出并驱动电机
        ESP_LOGI(TAG, "左轮实时速度: %f  右轮实时速度: %f", motor[0].motor_speed, motor[1].motor_speed);
        //ESP_LOGI(TAG, "motor_1_speed: %lld  motor_2_speed: %lld", motor_get_total_count(0), motor_get_total_count(1) );
       
    
    }

}




#include "bsp_system.h"

static const char *TAG = "main";

void app_main(void) 
{
    ESP_LOGI(TAG, "系统初始化中...");
    wifi_manager_init(); // 初始化WiFi管理
    // 3. 扫描并自动连接信号最强的已注册网络
    
    if (!wifi_manager_connect_best_sta()) {
        ESP_LOGE(TAG, "自动连接失败，附近没有熟悉的网络。");
    }

    tcp_server_init(); // 初始化TCP服务器任务
    ESP_LOGI(TAG, "系统初始化完成，进入主循环...");

    while (1) 
    {
        // 主循环可以执行其他任务或保持空闲
        vTaskDelay(pdMS_TO_TICKS(1000)); // 每秒打印一次日志
    }
}

*/

#include "bsp_system.h"

static const char *TAG = "main";
bool init_ok = false;//初始化成功后置1全部任务才会开始运行

void app_main(void)
{
    ESP_LOGI(TAG, "系统初始化中...");
    //ws2812_init();     // 初始化WS2812 LED
    //chao_init();        // 初始化超声波传感器
    //buzzer_init();     // 初始化蜂鸣器
    //xTaskCreatePinnedToCore(alert_task, "alert_task", 1024 * 3, NULL, 2, NULL, 1); // 超声波避障报警任务 10Hz
    //battery_adc_init();
    
    wifi_manager_init(); // 初始化WiFi管理
    if (!wifi_manager_connect_best_sta()) {
        ESP_LOGE(TAG, "自动连接失败，附近没有熟悉的网络。");
    }
    vTaskDelay(pdMS_TO_TICKS(3000));//等待WiFi连接

   //tcp_server_init(); // 初始化TCP服务器任务
   //vTaskDelay(pdMS_TO_TICKS(3000));//等待WiFi连接和TCP服务器启动

    //car_pid_init(); // 初始化小车整体PID（级联PID外环）
    ano_udp_init(); // 初始化ANO协议UDP通信（用于PID调试上位机）

    motor_init(); // 初始化电机驱动和控制任务
    vTaskDelay(pdMS_TO_TICKS(3000));//等待电机控制任务启动

    //IIC_init(); // 初始化IIC通信
    //mpu6050_Init(); // 初始化MPU6050 IMU
    //vTaskDelay(pdMS_TO_TICKS(3000));//等待电机控制任务启动
    
    
    ESP_LOGI(TAG, "剩余空闲堆栈: %d 字节\n", xPortGetFreeHeapSize());	//打印剩余堆栈大小
    vTaskDelay(pdMS_TO_TICKS(1000));

    init_ok = true; // 所有初始化完成，设置标志位允许其他任务开始运行

}



