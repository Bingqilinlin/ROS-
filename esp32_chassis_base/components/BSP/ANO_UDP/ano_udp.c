#include "ano_udp.h"

static const char *TAG = "ANO_UDP";

// 字节提取宏（移位版本，兼容右值，无取地址问题）
#define BYTE0(x) ((uint8_t)((x) & 0xFF))
#define BYTE1(x) ((uint8_t)(((uint16_t)(x)) >> 8))
#define BYTE2(x) ((uint8_t)(((uint32_t)(x)) >> 16))
#define BYTE3(x) ((uint8_t)(((uint32_t)(x)) >> 24))

// ===================== ANO 协议常量 =====================
#define ANO_HEAD_SEND    0xAA  // 设备→上位机 帧头第二字节
#define ANO_HEAD_RECV    0xAF  // 上位机→设备 帧头第二字节

#define ANO_FUNC_VERSION  0x00
#define ANO_FUNC_STATUS   0x01
#define ANO_FUNC_SENSOR   0x02
#define ANO_FUNC_RC       0x03
#define ANO_FUNC_POWER    0x05
#define ANO_FUNC_MOTOR    0x06
#define ANO_FUNC_CHECK    0xEF
#define ANO_FUNC_PID1     0x10
#define ANO_FUNC_PID2     0x11
#define ANO_FUNC_PID3     0x12
#define ANO_FUNC_PID4     0x13
#define ANO_FUNC_PID5     0x14
#define ANO_FUNC_PID6     0x15

// 功能码 0x02 子命令
#define ANO_SUB_PID_ALL   0x01
#define ANO_SUB_CALIB_ACC 0x01
#define ANO_SUB_CALIB_GYR 0x02
#define ANO_SUB_CALIB_BOTH 0x03
#define ANO_SUB_VERSION   0xA0
#define ANO_SUB_RESET     0xA1

// 版本信息
#define ANO_HW_TYPE      4
#define ANO_HW_VER       100
#define ANO_SW_VER       100
#define ANO_PROTO_VER    200
#define ANO_BOOT_VER     100

// 发送调度（10ms 基准周期）
#define SEND_PERIOD_MS   10
#define SENSOR_DIV       5    // 50ms
#define STATUS_DIV       20   // 200ms
#define MOTOR_DIV        20   // 200ms
#define POWER_DIV        50   // 500ms

// ===================== 全局状态 =====================
static int s_sock = -1;
static struct sockaddr_in s_dest_addr;
static bool s_dest_valid = false;
static uint8_t s_tx_buf[50];
static bool s_req_pid = false;
static bool s_req_version = false;

// ===================== 校验和（累加和，非异或） =====================
static uint8_t ano_sum(const uint8_t *buf, uint8_t len)
{
    uint8_t s = 0;
    for (uint8_t i = 0; i < len; i++) s += buf[i];
    return s;
}

// ===================== UDP 发送 =====================
static void ano_send(const uint8_t *data, uint8_t len)
{
    if (!s_dest_valid || s_sock < 0) return;
    sendto(s_sock, data, len, 0,
           (struct sockaddr *)&s_dest_addr, sizeof(s_dest_addr));
}

// ===================== 发送 ACK =====================
static void ano_send_check(uint8_t func_id, uint8_t recv_sum)
{
    s_tx_buf[0] = 0xAA;
    s_tx_buf[1] = ANO_HEAD_SEND;
    s_tx_buf[2] = ANO_FUNC_CHECK;
    s_tx_buf[3] = 2;
    s_tx_buf[4] = func_id;
    s_tx_buf[5] = recv_sum;
    s_tx_buf[6] = ano_sum(s_tx_buf, 6);
    ano_send(s_tx_buf, 7);
}

// ===================== 发送函数 =====================

static void ano_send_version(void)
{
    uint8_t *p = s_tx_buf;
    *p++ = 0xAA;
    *p++ = ANO_HEAD_SEND;
    *p++ = ANO_FUNC_VERSION;
    uint8_t *len_p = p++;  // 长度稍后回填

    *p++ = ANO_HW_TYPE;
    *p++ = BYTE1(ANO_HW_VER);
    *p++ = BYTE0(ANO_HW_VER);
    *p++ = BYTE1(ANO_SW_VER);
    *p++ = BYTE0(ANO_SW_VER);
    *p++ = BYTE1(ANO_PROTO_VER);
    *p++ = BYTE0(ANO_PROTO_VER);
    *p++ = BYTE1(ANO_BOOT_VER);
    *p++ = BYTE0(ANO_BOOT_VER);

    *len_p = (uint8_t)(p - s_tx_buf - 4);  // 数据长度 = 总长 - 帧头(2) - 功能码(1) - 长度(1)
    *p = ano_sum(s_tx_buf, (uint8_t)(p - s_tx_buf));
    ano_send(s_tx_buf, (uint8_t)(p - s_tx_buf + 1));
}

static void ano_send_status(void)
{
    uint8_t *p = s_tx_buf;
    *p++ = 0xAA;
    *p++ = ANO_HEAD_SEND;
    *p++ = ANO_FUNC_STATUS;
    uint8_t *len_p = p++;

    // Roll, Pitch, Yaw — 目前没有姿态解算，填 0
    int16_t r = 0, pi = 0, y = 0;
    *p++ = BYTE1(r);  *p++ = BYTE0(r);
    *p++ = BYTE1(pi); *p++ = BYTE0(pi);
    *p++ = BYTE1(y);  *p++ = BYTE0(y);

    // 高度 (s32, 填0)
    int32_t alt = 0;
    *p++ = BYTE3(alt); *p++ = BYTE2(alt);
    *p++ = BYTE1(alt); *p++ = BYTE0(alt);

    // 飞行模式 + 解锁状态
    *p++ = 0;  // fly_mode
    *p++ = 0;  // armed

    *len_p = (uint8_t)(p - s_tx_buf - 4);
    *p = ano_sum(s_tx_buf, (uint8_t)(p - s_tx_buf));
    ano_send(s_tx_buf, (uint8_t)(p - s_tx_buf + 1));
}

static void ano_send_sensor(void)
{
    uint8_t *p = s_tx_buf;
    *p++ = 0xAA;
    *p++ = ANO_HEAD_SEND;
    *p++ = ANO_FUNC_SENSOR;
    uint8_t *len_p = p++;

    // 加速度（从 MPU6050 任务已写入的全局变量读取）
    int16_t ax = Send_Data.Sensor_Str.Accelerometer.X_data;
    int16_t ay = Send_Data.Sensor_Str.Accelerometer.Y_data;
    int16_t az = Send_Data.Sensor_Str.Accelerometer.Z_data;
    *p++ = BYTE1(ax); *p++ = BYTE0(ax);
    *p++ = BYTE1(ay); *p++ = BYTE0(ay);
    *p++ = BYTE1(az); *p++ = BYTE0(az);

    // 陀螺仪
    int16_t gx = Send_Data.Sensor_Str.Gyroscope.X_data;
    int16_t gy = Send_Data.Sensor_Str.Gyroscope.Y_data;
    int16_t gz = Send_Data.Sensor_Str.Gyroscope.Z_data;
    *p++ = BYTE1(gx); *p++ = BYTE0(gx);
    *p++ = BYTE1(gy); *p++ = BYTE0(gy);
    *p++ = BYTE1(gz); *p++ = BYTE0(gz);

    // 磁力计（无硬件，填0）
    int16_t zero = 0;
    for (int i = 0; i < 3; i++) {
        *p++ = BYTE1(zero); *p++ = BYTE0(zero);
    }

    // 气压计（无硬件，填0）
    int32_t baro = 0;
    *p++ = BYTE3(baro); *p++ = BYTE2(baro);
    *p++ = BYTE1(baro); *p++ = BYTE0(baro);

    *len_p = (uint8_t)(p - s_tx_buf - 4);
    *p = ano_sum(s_tx_buf, (uint8_t)(p - s_tx_buf));
    ano_send(s_tx_buf, (uint8_t)(p - s_tx_buf + 1));
}

static void ano_send_power(void)
{
    uint8_t *p = s_tx_buf;
    *p++ = 0xAA;
    *p++ = ANO_HEAD_SEND;
    *p++ = ANO_FUNC_POWER;
    uint8_t *len_p = p++;

    // 电压（mV），Power_Voltage 单位是 V
    uint16_t voltage_mv = (uint16_t)(Send_Data.Sensor_Str.Power_Voltage * 1000.0f);
    uint16_t current_ma = 0;  // 无电流检测，填0

    *p++ = BYTE1(voltage_mv); *p++ = BYTE0(voltage_mv);
    *p++ = BYTE1(current_ma); *p++ = BYTE0(current_ma);

    *len_p = (uint8_t)(p - s_tx_buf - 4);
    *p = ano_sum(s_tx_buf, (uint8_t)(p - s_tx_buf));
    ano_send(s_tx_buf, (uint8_t)(p - s_tx_buf + 1));
}

static void ano_send_motor(void)
{
    uint8_t *p = s_tx_buf;
    *p++ = 0xAA;
    *p++ = ANO_HEAD_SEND;
    *p++ = ANO_FUNC_MOTOR;
    uint8_t *len_p = p++;

    // 电机速度 mm/s 转为 int16 发送（上位机可查看转速曲线）
    int16_t m1 = (int16_t)motor[0].motor_speed;
    int16_t m2 = (int16_t)motor[1].motor_speed;
    int16_t m3 = (int16_t)(car_linear_speed);
    int16_t m4 = (int16_t)(car_angular_speed * 1000.0f);  // rad/s → mrad/s
    int16_t zero = 0;

    *p++ = BYTE1(m1); *p++ = BYTE0(m1);
    *p++ = BYTE1(m2); *p++ = BYTE0(m2);
    *p++ = BYTE1(m3); *p++ = BYTE0(m3);
    *p++ = BYTE1(m4); *p++ = BYTE0(m4);
    for (int i = 0; i < 4; i++) {
        *p++ = BYTE1(zero); *p++ = BYTE0(zero);
    }

    *len_p = (uint8_t)(p - s_tx_buf - 4);
    *p = ano_sum(s_tx_buf, (uint8_t)(p - s_tx_buf));
    ano_send(s_tx_buf, (uint8_t)(p - s_tx_buf + 1));
}

static void ano_send_pid(uint8_t group,
                         float p1_p, float p1_i, float p1_d,
                         float p2_p, float p2_i, float p2_d,
                         float p3_p, float p3_i, float p3_d)
{
    uint8_t *p = s_tx_buf;
    *p++ = 0xAA;
    *p++ = ANO_HEAD_SEND;
    *p++ = 0x10 + group - 1;
    uint8_t *len_p = p++;

    int16_t t;
    t = (int16_t)(p1_p * 1000.0f); *p++ = BYTE1(t); *p++ = BYTE0(t);
    t = (int16_t)(p1_i * 1000.0f); *p++ = BYTE1(t); *p++ = BYTE0(t);
    t = (int16_t)(p1_d * 1000.0f); *p++ = BYTE1(t); *p++ = BYTE0(t);
    t = (int16_t)(p2_p * 1000.0f); *p++ = BYTE1(t); *p++ = BYTE0(t);
    t = (int16_t)(p2_i * 1000.0f); *p++ = BYTE1(t); *p++ = BYTE0(t);
    t = (int16_t)(p2_d * 1000.0f); *p++ = BYTE1(t); *p++ = BYTE0(t);
    t = (int16_t)(p3_p * 1000.0f); *p++ = BYTE1(t); *p++ = BYTE0(t);
    t = (int16_t)(p3_i * 1000.0f); *p++ = BYTE1(t); *p++ = BYTE0(t);
    t = (int16_t)(p3_d * 1000.0f); *p++ = BYTE1(t); *p++ = BYTE0(t);

    *len_p = (uint8_t)(p - s_tx_buf - 4);
    *p = ano_sum(s_tx_buf, (uint8_t)(p - s_tx_buf));
    ano_send(s_tx_buf, (uint8_t)(p - s_tx_buf + 1));
}

// ===================== 发送 PID 数据（按当前实际值） =====================
static void ano_send_pid1(void)
{
    // Group 1: 左电机 PID | 右电机 PID | 线速度 PID
    ano_send_pid(1,
        motor[0].pid.Kp, motor[0].pid.Ki, motor[0].pid.Kd,
        motor[1].pid.Kp, motor[1].pid.Ki, motor[1].pid.Kd,
        car_linear_pid.Kp, car_linear_pid.Ki, car_linear_pid.Kd);
}

static void ano_send_pid2(void)
{
    // Group 2: 角速度 PID | 预留(0) | 预留(0)
    ano_send_pid(2,
        car_angular_pid.Kp, car_angular_pid.Ki, car_angular_pid.Kd,
        0, 0, 0,
        0, 0, 0);
}

static void ano_send_pid_empty(uint8_t group)
{
    ano_send_pid(group, 0, 0, 0, 0, 0, 0, 0, 0, 0);
}

// ===================== 接收解析（UDP 有边界，无需状态机处理粘包） =====================

static float ano_parse_pid_val(const uint8_t *data)
{
    return (float)((int16_t)((data[0] << 8) | data[1])) / 1000.0f;
}

static void ano_handle_pid_write(uint8_t func_id, const uint8_t *payload)
{
    switch (func_id) {
    case ANO_FUNC_PID1:
        // 左电机 PID
        update_pid(&motor[0].pid,
            ano_parse_pid_val(&payload[0]),   // Kp
            ano_parse_pid_val(&payload[2]),   // Ki
            ano_parse_pid_val(&payload[4]),   // Kd
            motor[0].pid.k_ff);                // 保持原有前馈
        set_out_limit(&motor[0].pid, 200, -200);

        // 右电机 PID
        update_pid(&motor[1].pid,
            ano_parse_pid_val(&payload[6]),
            ano_parse_pid_val(&payload[8]),
            ano_parse_pid_val(&payload[10]),
            motor[1].pid.k_ff);
        set_out_limit(&motor[1].pid, 200, -200);

        // 线速度 PID
        /*
        update_pid(&car_linear_pid,
            ano_parse_pid_val(&payload[12]),
            ano_parse_pid_val(&payload[14]),
            ano_parse_pid_val(&payload[16]),
            car_linear_pid.k_ff);
        set_out_limit(&car_linear_pid, 300, -300);

        ESP_LOGI(TAG, "PID1 updated: M0(%.4f,%.4f,%.4f) M1(%.4f,%.4f,%.4f) L(%.4f,%.4f,%.4f)",
                 (double)motor[0].pid.Kp, (double)motor[0].pid.Ki, (double)motor[0].pid.Kd,
                 (double)motor[1].pid.Kp, (double)motor[1].pid.Ki, (double)motor[1].pid.Kd,
                 (double)car_linear_pid.Kp, (double)car_linear_pid.Ki, (double)car_linear_pid.Kd);
        break;
        */
       // 3. 【核心修改】将原本的线速度 PID 挪用为两轮的目标速度
        // 匿名上位机发送的值放大了1000倍，ano_parse_pid_val 会自动除以 1000.0f 恢复
        out_left_speed  = ano_parse_pid_val(&payload[12]) * 1000; // 用线速度Kp控制左轮目标速度
        out_right_speed = ano_parse_pid_val(&payload[14]) * 1000; // 用线速度Ki控制右轮目标速度

    case ANO_FUNC_PID2:
        // 角速度 PID
        update_pid(&car_angular_pid,
            ano_parse_pid_val(&payload[0]),
            ano_parse_pid_val(&payload[2]),
            ano_parse_pid_val(&payload[4]),
            car_angular_pid.k_ff);
        set_out_limit(&car_angular_pid, 2.0f, -2.0f);

        ESP_LOGI(TAG, "PID2 updated: A(%.4f,%.4f,%.4f)",
                 (double)car_angular_pid.Kp, (double)car_angular_pid.Ki, (double)car_angular_pid.Kd);
        break;

    default:
        break;  // PID3-PID6: 忽略
    }
}

static void ano_parse_frame(const uint8_t *data, uint8_t len)
{
    if (len < 5) return;
    if (data[0] != 0xAA || data[1] != ANO_HEAD_RECV) return;

    uint8_t func_id  = data[2];
    uint8_t data_len = data[3];

    if (data_len + 5 != len) return;

    // 校验
    uint8_t sum = ano_sum(data, len - 1);
    if (sum != data[len - 1]) return;

    const uint8_t *payload = &data[4];

    // ============ 功能码 0x01: 校准命令 ============
    if (func_id == 0x01) {
        if (data_len >= 1) {
            if (payload[0] == ANO_SUB_CALIB_ACC) {
                ESP_LOGI(TAG, "收到加速度计校准命令");
                mpu6050_calibrate(500);
            } else if (payload[0] == ANO_SUB_CALIB_BOTH) {
                ESP_LOGI(TAG, "收到全校准命令");
                mpu6050_calibrate(500);
            }
        }
        return;
    }

    // ============ 功能码 0x02: 数据请求 ============
    if (func_id == 0x02) {
        if (data_len >= 1) {
            if (payload[0] == ANO_SUB_PID_ALL) {
                s_req_pid = true;
            } else if (payload[0] == ANO_SUB_VERSION) {
                s_req_version = true;
            } else if (payload[0] == ANO_SUB_RESET) {
                ESP_LOGI(TAG, "收到恢复默认参数命令");
                car_pid_init();
                update_pid(&motor[0].pid, 0.15f, 0.03f, 0.0f, 0.25f);
                update_pid(&motor[1].pid, 0.15f, 0.03f, 0.0f, 0.26f);
                set_out_limit(&motor[0].pid, 200, -200);
                set_out_limit(&motor[1].pid, 200, -200);
            }
        }
        return;
    }

    // ============ 功能码 0x10-0x15: PID 写入 ============
    if (func_id >= ANO_FUNC_PID1 && func_id <= ANO_FUNC_PID6) {
        if (data_len >= 18) {  // 3组 P/I/D × 2字节 = 18字节
            ano_handle_pid_write(func_id, payload);
            ano_send_check(func_id, sum);
        }
        return;
    }
}

// ===================== UDP 接收任务 =====================
static void ano_recv_task(void *arg)
{
    uint8_t buf[128];

    while (1) {
        struct sockaddr_in src_addr;
        socklen_t src_len = sizeof(src_addr);
        int len = recvfrom(s_sock, buf, sizeof(buf), 0,
                           (struct sockaddr *)&src_addr, &src_len);

        if (len > 0) {
            // 保存/更新目标地址（上位机可能更换 IP）
            memcpy(&s_dest_addr, &src_addr, sizeof(s_dest_addr));
            s_dest_valid = true;

            ano_parse_frame(buf, (uint8_t)len);
        } else if (len < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
            ESP_LOGE(TAG, "recvfrom errno:%d", errno);
        }

        vTaskDelay(pdMS_TO_TICKS(2));  // 轻微让出 CPU
    }
}

// ===================== UDP 发送任务（周期调度） =====================
static void ano_send_task(void *arg)
{
    uint8_t cnt = 0;
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SEND_PERIOD_MS));

        if (!s_dest_valid) continue;

        // 按需发送（优先级高于周期数据）
        if (s_req_version) {
            s_req_version = false;
            ano_send_version();
        }

        if (s_req_pid) {
            s_req_pid = false;
            ano_send_pid1();
            vTaskDelay(pdMS_TO_TICKS(2));
            ano_send_pid2();
            vTaskDelay(pdMS_TO_TICKS(2));
            ano_send_pid_empty(3);
            vTaskDelay(pdMS_TO_TICKS(2));
            ano_send_pid_empty(4);
            vTaskDelay(pdMS_TO_TICKS(2));
            ano_send_pid_empty(5);
            vTaskDelay(pdMS_TO_TICKS(2));
            ano_send_pid_empty(6);
        }

        // 周期数据
        if (cnt % SENSOR_DIV == (SENSOR_DIV - 1)) {
            ano_send_sensor();
        }
        if (cnt % STATUS_DIV == (STATUS_DIV - 1)) {
            ano_send_status();
        }
        if (cnt % MOTOR_DIV == (MOTOR_DIV - 1)) {
            ano_send_motor();
        }
        if (cnt % POWER_DIV == (POWER_DIV - 1)) {
            ano_send_power();
        }

        cnt++;
    }
}

// ===================== 初始化 =====================
void ano_udp_init(void)
{
    ESP_LOGI(TAG, "ANO UDP 初始化...");

    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_sock < 0) {
        ESP_LOGE(TAG, "socket() 失败 errno:%d", errno);
        return;
    }

    struct sockaddr_in local_addr = {
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_family      = AF_INET,
        .sin_port        = htons(ANO_UDP_PORT),
    };

    if (bind(s_sock, (struct sockaddr *)&local_addr, sizeof(local_addr)) != 0) {
        ESP_LOGE(TAG, "bind() 失败 errno:%d", errno);
        close(s_sock);
        s_sock = -1;
        return;
    }

    // 接收超时 50ms
    struct timeval tv = { .tv_sec = 0, .tv_usec = 50000 };
    setsockopt(s_sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    xTaskCreatePinnedToCore(ano_recv_task, "ano_recv", 1024 * 4, NULL, 6, NULL, 0);
    xTaskCreatePinnedToCore(ano_send_task, "ano_send", 1024 * 4, NULL, 4, NULL, 1);

    ESP_LOGI(TAG, "ANO UDP 初始化完成，端口: %d", ANO_UDP_PORT);
}
