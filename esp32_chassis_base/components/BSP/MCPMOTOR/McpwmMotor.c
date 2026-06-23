#include "McpwmMotor.h"
// 定义两个数组，分别存储左右轮最近 10 次的速度
//#define FILTER_SIZE 5
//float speed_history_L[FILTER_SIZE] = {0};
//float speed_history_R[FILTER_SIZE] = {0};
//int filter_index = 0;

float out_left_speed;
float out_right_speed;

// 全局电机配置数组
motor_config_t motors[MAX_MOTORS] = {0};
bool stby_initialized = false;

/**
 * @brief 电机初始化函数
 * * @param motor_id 电机ID (0 或 1)
 * @param in1     
 * @param in2    
 * @param pwm_pin  
 */
// 无参数版本，自动初始化两个电机
void motor_init(void) {
    // 1. 初始化 STBY 引脚（仅执行一次）
    if (!stby_initialized) {
        gpio_reset_pin(MOTOR_STBY_PIN);
        gpio_set_direction(MOTOR_STBY_PIN, GPIO_MODE_OUTPUT);
        gpio_set_level(MOTOR_STBY_PIN, 1); // 解除待机
        stby_initialized = true;
    }

    // ====================== 配置电机1 ======================
    int motor_id = 0;
    if (motor_id < 0 || motor_id >= MAX_MOTORS) {
        printf("Error: Invalid motor_id!\n");
        return;
    }

    // 固定引脚
    motors[motor_id].in1_pin = MOTOR_1_in1_pin;
    motors[motor_id].in2_pin = MOTOR_1_in2_pin;
    motors[motor_id].pwm_channel = (ledc_channel_t)motor_id;
    motors[motor_id].is_initialized = true;

    // 配置 IN1 / IN2 输出
    gpio_config_t io_conf1 = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << MOTOR_1_in1_pin) | (1ULL << MOTOR_1_in2_pin),
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE
    };
    gpio_config(&io_conf1);
    gpio_set_level(MOTOR_1_in1_pin, 0);
    gpio_set_level(MOTOR_1_in2_pin, 0);

    // ====================== 配置电机2 ======================
    motor_id = 1;
    if (motor_id < 0 || motor_id >= MAX_MOTORS) {
        printf("Error: Invalid motor_id!\n");
        return;
    }

    // 固定引脚
    motors[motor_id].in1_pin = MOTOR_2_in2_pin;
    motors[motor_id].in2_pin = MOTOR_2_in1_pin;
    motors[motor_id].pwm_channel = (ledc_channel_t)motor_id;
    motors[motor_id].is_initialized = true;

    // 配置 IN1 / IN2 输出
    gpio_config_t io_conf2 = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << MOTOR_2_in1_pin) | (1ULL << MOTOR_2_in2_pin),
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE
    };
    gpio_config(&io_conf2);
    gpio_set_level(MOTOR_2_in1_pin, 0);
    gpio_set_level(MOTOR_2_in2_pin, 0);

    // ====================== 共用 LEDC 定时器配置 ======================
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = MOTOR_LEDC_MODE,
        .timer_num        = MOTOR_LEDC_TIMER,
        .duty_resolution  = MOTOR_LEDC_DUTY_RES,
        .freq_hz          = MOTOR_LEDC_FREQ_HZ,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ledc_timer_config(&ledc_timer);

    // 配置电机1 PWM 通道
    ledc_channel_config_t ledc_ch1 = {
        .speed_mode     = MOTOR_LEDC_MODE,
        .channel        = 0,
        .timer_sel      = MOTOR_LEDC_TIMER,
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = MOTOR_1_pwm_pin,
        .duty           = 0,
        .hpoint         = 0
    };
    ledc_channel_config(&ledc_ch1);

    // 配置电机2 PWM 通道
    ledc_channel_config_t ledc_ch2 = {
        .speed_mode     = MOTOR_LEDC_MODE,
        .channel        = 1,
        .timer_sel      = MOTOR_LEDC_TIMER,
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = MOTOR_2_pwm_pin,
        .duty           = 0,
        .hpoint         = 0
    };
    ledc_channel_config(&ledc_ch2);

    // ====================== 电机初始化 ======================
    motor[0].per_pulse_distance = 0.14f; // 设置每个脉冲对应的距离，单位mm
    motor[0].motor_speed = 0.0f;
    motor[0].last_encoder_count = 0;
    update_pid(&motor[0].pid, 0.7f, 0.12f, 0.06f , 0.6559f); // PID参数需要根据实际情况调整
    motor[1].per_pulse_distance = 0.14f; // 设置每个脉冲对应的距离，单位mm
    motor[1].motor_speed = 0.0f;
    motor[1].last_encoder_count = 0;
    update_pid(&motor[1].pid, 0.1f, 0.0f, 0.05f , 0.6865f); // PID参数需要根据实际情况调整
    set_out_limit(&motor[0].pid, 1023, -1023); // 设置输出限幅，防止过大导致系统不稳定
    set_out_limit(&motor[1].pid, 1023, -1023); // 设置输出限幅，防止过大导致系统不稳定

    motor_encoder_init(); // 初始化编码器
    xTaskCreatePinnedToCore(motor_control_task, "motor_control_task", 1024 * 8, NULL, 3, NULL, 1); // 创建电机控制任务，优先级设为3，堆栈建议8KB

}

/**
 * @brief 电机驱动函数
 * * @param motor_id 电机ID (0 或 1)
 * @param speed    速度，范围 -100 到 100。大于0前进，小于0后退，等于0制动。
 */
void motor_drive(int motor_id, int speed) {
    if (motor_id < 0 || motor_id >= MAX_MOTORS || !motors[motor_id].is_initialized) {
        return;
    }

    int in1 = motors[motor_id].in1_pin;
    int in2 = motors[motor_id].in2_pin;
    ledc_channel_t channel = motors[motor_id].pwm_channel;

   

    // 3. 限制最终输出不能超过硬件 10 位分辨率（1023）
    if (speed > 1023) speed = 1023;
    if (speed < -1023) speed = -1023;

    // 4. 计算绝对值占空比
    uint32_t duty = abs(speed);

    // 5. 控制方向引脚
    if (speed > 0) {
        // 前进
        gpio_set_level(in1, 1);
        gpio_set_level(in2, 0);
    } else if (speed < 0) {
        // 后退
        gpio_set_level(in1, 0);
        gpio_set_level(in2, 1);
    } else {
        // 停止 (短刹车/制动)
        gpio_set_level(in1, 1);
        gpio_set_level(in2, 1); 
    }

    // 6. 更新 PWM 占空比
    ledc_set_duty(MOTOR_LEDC_MODE, channel, duty);
    ledc_update_duty(MOTOR_LEDC_MODE, channel);
}


void motor_control_task(void *arg) {

    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t frequency = 40; // 10ms 周期执行，40Hz 控制频率

    float corrected_linear = 0.0f;
    float corrected_angular = 0.0f;


    while (1)
    {
        vTaskDelayUntil(&last_wake_time, frequency);
        if(!init_ok) continue;

        // ============ 级联 PID 架构 ============
      /*
        // 1. 从编码器读取当前轮速
        update_motor_speed(motor,
                           esp_timer_get_time() / 1000.0f,
                           motor_get_total_count(0),
                           motor_get_total_count(1));

        // 2. 运动学正解：轮速 → 小车当前线速度/角速度
        kinematic_forward(motor[0].motor_speed,
                          motor[1].motor_speed,
                          &car_linear_speed,
                          &car_angular_speed);

        // 3. 外环：小车整体 PID（线速度 + 角速度）
        update_target(&car_linear_pid, Receive_Data.Control_Str.X_speed);
        update_target(&car_angular_pid, Receive_Data.Control_Str.Z_speed);

        corrected_linear  = update(&car_linear_pid, car_linear_speed);
        corrected_angular = update(&car_angular_pid, car_angular_speed);

        // 4. 运动学逆解：修正后的小车速度 → 目标轮速
        kinematic_inverse(corrected_linear,
                          corrected_angular,
                          &out_left_speed,
                          &out_right_speed);

        // 5. 内环：车轮速度 PID → 电机 PWM
        update_target(&motor[0].pid, out_left_speed);
        update_target(&motor[1].pid, out_right_speed);

        motor_drive(0, update(&motor[0].pid, get_motor_speed(&motor[0])));
        motor_drive(1, update(&motor[1].pid, get_motor_speed(&motor[1])));
 
         kinematic_inverse(Receive_Data.Control_Str.X_speed, 
                          Receive_Data.Control_Str.Z_speed, 
                          &out_left_speed, 
                          &out_right_speed ); // 计算目标左右轮速度
  */   
        

        update_target(&motor[0].pid, out_left_speed);
        update_target(&motor[1].pid, out_right_speed);
  
        
        update_motor_speed(motor,
                           esp_timer_get_time() / 1000.0f, //单位毫秒 
                           motor_get_total_count(0), 
                           motor_get_total_count(1) );

        motor_drive(0, update( &motor[0].pid, get_motor_speed( &motor[0]) ) ); // 将当前速度传入 PID 控制器，计算输出并驱动电机
        motor_drive(1, update( &motor[1].pid, get_motor_speed( &motor[1]) ) ); // 将当前速度传入 PID 控制器，计算输出并驱动电机
 /*
        float raw_speed_L = get_motor_speed(&motor[0]);
        float raw_speed_R = get_motor_speed(&motor[1]);

        // 2. 滑动平均滤波更新
        speed_history_L[filter_index] = raw_speed_L;
        speed_history_R[filter_index] = raw_speed_R;
        filter_index = (filter_index + 1) % FILTER_SIZE; // 循环索引

        // 3. 计算平均速度
        float avg_speed_L = 0;
        float avg_speed_R = 0;
        for(int i = 0; i < FILTER_SIZE; i++) {
            avg_speed_L += speed_history_L[i];
            avg_speed_R += speed_history_R[i];
        }
        avg_speed_L /= FILTER_SIZE;
        avg_speed_R /= FILTER_SIZE;

        motor_drive(0, update( &motor[0].pid, avg_speed_L ) ); // 将当前速度传入 PID 控制器，计算输出并驱动电机
        motor_drive(1, update( &motor[1].pid, avg_speed_R ) ); // 将当前速度传入 PID 控制器，计算输出并驱动电机
   
           
        // 【核心修正】：对测得的原始速度进行一阶低通滤波
        // 在任务开头定义一个滤波系数（0.0 ~ 1.0 之间）
        // 数值越小越平滑，但延迟稍大。0.2~0.3 是常用黄金值
        const float alpha = 0.25f; 
        static float filtered_speed_left = 0.0f;
        static float filtered_speed_right = 0.0f;
        float raw_speed_left = get_motor_speed(&motor[0]);
        float raw_speed_right = get_motor_speed(&motor[1]);

        filtered_speed_left = (alpha * raw_speed_left) + ((1.0f - alpha) * filtered_speed_left);
        filtered_speed_right = (alpha * raw_speed_right) + ((1.0f - alpha) * filtered_speed_right);

        // 把平滑后的速度喂给 PID 和 打印曲线
        motor_drive(0, update(&motor[0].pid, filtered_speed_left));
        motor_drive(1, update(&motor[1].pid, filtered_speed_right));
        
        motor_drive(0, update( &motor[0].pid, get_motor_speed( &motor[0]) ) ); // 将当前速度传入 PID 控制器，计算输出并驱动电机
        motor_drive(1, update( &motor[1].pid, get_motor_speed( &motor[1]) ) ); // 将当前速度传入 PID 控制器，计算输出并驱动电机
  

        static float accumulated_left = 0.0f;
        static float accumulated_right = 0.0f;

        // 在循环里：
        float pid_out_left = update(&motor[0].pid, get_motor_speed(&motor[0]));
        float pid_out_right = update(&motor[1].pid, get_motor_speed(&motor[1]));

        accumulated_left += pid_out_left * 0.5f;   // 累加，系数可调
        accumulated_right += pid_out_right * 0.5f; // 

        // 限幅
        if (accumulated_left > 1023) accumulated_left = 1023;
        if (accumulated_left < -1023) accumulated_left = -1023;
        if (accumulated_right > 1023) accumulated_right = 1023;
        if (accumulated_right < -1023) accumulated_right = -1023;

        motor_drive(0, (int)accumulated_left);
        motor_drive(1, (int)accumulated_right);
 */

    }
}