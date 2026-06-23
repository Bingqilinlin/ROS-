#include "tcp.h"

// ===================== 宏定义 =====================
#define LISTEN_PORT          20000
#define KEEPALIVE_IDLE       30
#define KEEPALIVE_INTERVAL   5
#define KEEPALIVE_COUNT      5
#define SEND_TIMEOUT_US      30000   // send() 最大阻塞 30ms
#define RECV_TIMEOUT_US      5000    // recv() 最大阻塞 5ms（替代 MSG_DONTWAIT + delay）
#define SEND_INTERVAL_MS     20      // 发送周期 20ms

// ===================== 全局变量 =====================
static const char *TAG = "TCP_SERVER";
static int s_listen_sock              = -1;
static int s_client_sock              = -1;
static volatile bool s_connected      = false;   // volatile：多任务安全
static SemaphoreHandle_t s_send_mutex = NULL;

volatile SEND_DATA    Send_Data;
volatile RECEIVE_DATA Receive_Data;

// ===================== 校验和 =====================
uint8_t Check_Sum(unsigned char count, unsigned char mode)
{
    unsigned char sum = 0;
    const unsigned char *buf = (mode == 1) ? Send_Data.buffer : Receive_Data.buffer;
    for (unsigned char k = 0; k < count; k++) {
        sum ^= buf[k];
    }
    return sum;
}

// ===================== 速度解析 =====================
static float XYZ_Speed_Parse(uint8_t high, uint8_t low)
{
    return (float)((short)((high << 8) | low));
}

static void parse_speed_frame(const uint8_t *frame)
{
    memcpy(Receive_Data.buffer, frame, RECEIVE_DATA_SIZE);

    if (Receive_Data.buffer[9] != Check_Sum(9, 0)) return;

    Receive_Data.Control_Str.Frame_Header = frame[0];
    Receive_Data.Control_Str.Frame_Tail   = frame[10];

    Receive_Data.Control_Str.X_speed = XYZ_Speed_Parse(frame[3], frame[4]); // 速度偏移，确保正数范围更大，方便调试
    Receive_Data.Control_Str.Y_speed = XYZ_Speed_Parse(frame[5], frame[6]);
    Receive_Data.Control_Str.Z_speed = XYZ_Speed_Parse(frame[7], frame[8]) / 1000.0f;

    // 限速保护
    Receive_Data.Control_Str.X_speed = fmaxf(fminf(Receive_Data.Control_Str.X_speed,  500.0f), -500.0f);
    Receive_Data.Control_Str.Z_speed = fmaxf(fminf(Receive_Data.Control_Str.Z_speed,   1.0f),  -1.0f);

    //ESP_LOGD(TAG, "X=%.3f Y=%.3f Z=%.3f",
    //         Receive_Data.Control_Str.X_speed,
    //         Receive_Data.Control_Str.Y_speed,
     //        Receive_Data.Control_Str.Z_speed);
}

// ===================== 拆包/粘包处理 =====================
static uint8_t s_rx_cache[128];
static size_t  s_rx_cache_len = 0;

static void process_tcp_bytes(const uint8_t *data, size_t len)
{
    if (len == 0) return;

    if (s_rx_cache_len + len > sizeof(s_rx_cache)) {
        ESP_LOGW(TAG, "RX cache overflow, resetting");
        s_rx_cache_len = 0;
    }

    memcpy(s_rx_cache + s_rx_cache_len, data, len);
    s_rx_cache_len += len;

    while (s_rx_cache_len >= RECEIVE_DATA_SIZE) {
        // 找帧头
        size_t start = 0;
        while (start < s_rx_cache_len && s_rx_cache[start] != FRAME_HEADER) start++;

        if (start > 0) {
            memmove(s_rx_cache, s_rx_cache + start, s_rx_cache_len - start);
            s_rx_cache_len -= start;
        }

        if (s_rx_cache_len < RECEIVE_DATA_SIZE) return;

        if (s_rx_cache[0] == FRAME_HEADER && s_rx_cache[10] == FRAME_TAIL) {
            parse_speed_frame(s_rx_cache);
            memmove(s_rx_cache, s_rx_cache + RECEIVE_DATA_SIZE, s_rx_cache_len - RECEIVE_DATA_SIZE);
            s_rx_cache_len -= RECEIVE_DATA_SIZE;
        } else {
            memmove(s_rx_cache, s_rx_cache + 1, s_rx_cache_len - 1);
            s_rx_cache_len -= 1;
        }
    }
}

// ===================== Socket 管理 =====================
static void configure_client_socket(int sock)
{
    /* 禁用 Nagle：小包立即发出，降低数据帧延迟 */
    int nodelay = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

    /* send() 超时：防止网络抖动时 send 长时间阻塞卡住发送周期 */
    struct timeval snd_tv = { .tv_sec = 0, .tv_usec = SEND_TIMEOUT_US };
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &snd_tv, sizeof(snd_tv));

    /* recv() 超时：替代 MSG_DONTWAIT + vTaskDelay(2ms) 的轮询方案 */
    struct timeval rcv_tv = { .tv_sec = 0, .tv_usec = RECV_TIMEOUT_US };
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &rcv_tv, sizeof(rcv_tv));

    /* KeepAlive */
    int ka = 1, ki = KEEPALIVE_IDLE, kv = KEEPALIVE_INTERVAL, kc = KEEPALIVE_COUNT;
    setsockopt(sock, SOL_SOCKET,  SO_KEEPALIVE,  &ka, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPIDLE,  &ki, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPINTVL, &kv, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPCNT,   &kc, sizeof(int));
}

static void close_client_socket(void)
{
    if (s_client_sock != -1) {
        ESP_LOGW(TAG, "关闭客户端 socket=%d", s_client_sock);
        shutdown(s_client_sock, SHUT_RDWR);  // 让阻塞的 recv/send 立即返回
        close(s_client_sock);
        s_client_sock = -1;
    }
    s_connected = false;
}

// ===================== TCP Server 主任务（只负责接收命令） =====================
static void tcp_server_task(void *pvParameters)
{
    struct sockaddr_in dest_addr = {
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_family      = AF_INET,
        .sin_port        = htons(LISTEN_PORT),
    };

    while (1) {
        s_listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
        if (s_listen_sock < 0) {
            ESP_LOGE(TAG, "socket() 失败 errno:%d", errno);
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        int opt = 1;
        setsockopt(s_listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        if (bind(s_listen_sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr)) != 0) {
            ESP_LOGE(TAG, "bind() 失败 errno:%d", errno);
            close(s_listen_sock);
            s_listen_sock = -1;
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        if (listen(s_listen_sock, 1) != 0) {
            ESP_LOGE(TAG, "listen() 失败 errno:%d", errno);
            close(s_listen_sock);
            s_listen_sock = -1;
            continue;
        }

        ESP_LOGI(TAG, "TCP 服务器启动，监听端口：%d", LISTEN_PORT);

        while (1) {
            struct sockaddr_storage source_addr;
            socklen_t addr_len = sizeof(source_addr);

            int sock = accept(s_listen_sock, (struct sockaddr *)&source_addr, &addr_len);
            if (sock < 0) {
                ESP_LOGE(TAG, "accept() 失败 errno:%d", errno);
                break;
            }

            configure_client_socket(sock);

            ESP_LOGI(TAG, "ROS 客户端已连接");
            s_client_sock  = sock;
            s_connected    = true;
            s_rx_cache_len = 0;

            /* 接收循环：SO_RCVTIMEO 控制超时，无需 vTaskDelay */
            while (s_connected) {
                uint8_t buf[64];
                int len = recv(s_client_sock, buf, sizeof(buf), 0);

                if (len > 0) {
                    process_tcp_bytes(buf, (size_t)len);
                } else if (len == 0) {
                    ESP_LOGW(TAG, "上位机主动断开 (FIN)");
                    s_connected = false;
                } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
                    ESP_LOGE(TAG, "recv() 错误 errno:%d", errno);
                    s_connected = false;
                }
                /* errno == EAGAIN：recv 超时（5ms），正常继续，不需要额外 delay */
            }

            close_client_socket();
        }

        if (s_listen_sock != -1) {
            close(s_listen_sock);
            s_listen_sock = -1;
        }
    }
}

// ===================== 数据发送 =====================
void tcp_send_to_ros(uint8_t *data, size_t len)
{
    if (!s_connected || s_client_sock == -1) return;

    if (xSemaphoreTake(s_send_mutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        ESP_LOGW(TAG, "获取发送锁超时，丢弃本帧");
        return;
    }

    /* 处理短写（send 可能不一次发完） */
    size_t to_write = len;
    while (to_write > 0) {
        int written = send(s_client_sock, data + (len - to_write), to_write, 0);
        if (written < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                ESP_LOGE(TAG, "send() 失败 errno:%d", errno);
                s_connected = false;
            }
            break;
        }
        to_write -= written;
    }

    xSemaphoreGive(s_send_mutex);
}

// ===================== 数据打包 =====================
void data_transition(void)
{
    if (!s_connected || !init_ok) return;

    Send_Data.Sensor_Str.Frame_Header = FRAME_HEADER;
    Send_Data.Sensor_Str.Frame_Tail   = FRAME_TAIL;

    Send_Data.Sensor_Str.X_speed = ((motor[0].motor_speed + motor[1].motor_speed) / 2);
    Send_Data.Sensor_Str.Y_speed = 0;
    Send_Data.Sensor_Str.Z_speed = ((motor[1].motor_speed - motor[0].motor_speed) / _WHEEL_DISTANCE) * 1000;

    /*Power_Voltage 用局部变量放大，避免每次调用都乘以 1000 导致溢出 */
    int16_t voltage_send = (int16_t)(Send_Data.Sensor_Str.Power_Voltage * 1000);

    Send_Data.buffer[0]  = Send_Data.Sensor_Str.Frame_Header;
    Send_Data.buffer[1]  = 0x00;   // 预留位，填0

    Send_Data.buffer[2]  = Send_Data.Sensor_Str.X_speed >> 8;
    Send_Data.buffer[3]  = Send_Data.Sensor_Str.X_speed;
    Send_Data.buffer[4]  = Send_Data.Sensor_Str.Y_speed >> 8;
    Send_Data.buffer[5]  = Send_Data.Sensor_Str.Y_speed;
    Send_Data.buffer[6]  = Send_Data.Sensor_Str.Z_speed >> 8;
    Send_Data.buffer[7]  = Send_Data.Sensor_Str.Z_speed;

    Send_Data.buffer[8]  = Send_Data.Sensor_Str.Accelerometer.X_data >> 8;
    Send_Data.buffer[9]  = Send_Data.Sensor_Str.Accelerometer.X_data;
    Send_Data.buffer[10] = Send_Data.Sensor_Str.Accelerometer.Y_data >> 8;
    Send_Data.buffer[11] = Send_Data.Sensor_Str.Accelerometer.Y_data;
    Send_Data.buffer[12] = Send_Data.Sensor_Str.Accelerometer.Z_data >> 8;
    Send_Data.buffer[13] = Send_Data.Sensor_Str.Accelerometer.Z_data;

    Send_Data.buffer[14] = Send_Data.Sensor_Str.Gyroscope.X_data >> 8;
    Send_Data.buffer[15] = Send_Data.Sensor_Str.Gyroscope.X_data;
    Send_Data.buffer[16] = Send_Data.Sensor_Str.Gyroscope.Y_data >> 8;
    Send_Data.buffer[17] = Send_Data.Sensor_Str.Gyroscope.Y_data;
    Send_Data.buffer[18] = Send_Data.Sensor_Str.Gyroscope.Z_data >> 8;
    Send_Data.buffer[19] = Send_Data.Sensor_Str.Gyroscope.Z_data;

    Send_Data.buffer[20] = voltage_send >> 8;
    Send_Data.buffer[21] = voltage_send;

    Send_Data.buffer[22] = Check_Sum(22, 1);
    Send_Data.buffer[23] = Send_Data.Sensor_Str.Frame_Tail;

    tcp_send_to_ros(Send_Data.buffer, 24);
}

// ===================== TCP 发送任务（20Hz） =====================
static void tcp_send_task(void *pvParameters)
{
    ESP_LOGI(TAG, "TCP 发送任务启动 (50hz)");
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        /* 使用 vTaskDelayUntil 保证严格 50Hz，不受 data_transition 执行时间影响 */
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SEND_INTERVAL_MS));
        data_transition();
    }
}

// ===================== 初始化 =====================
void tcp_server_init(void)
{
    ESP_LOGI(TAG, "TCP 服务器初始化...");

    s_send_mutex = xSemaphoreCreateMutex();
    configASSERT(s_send_mutex != NULL);

    xTaskCreatePinnedToCore(tcp_server_task, "tcp_server",  1024 * 6, NULL,  7, NULL, 0);
    xTaskCreatePinnedToCore(tcp_send_task,   "tcp_send",    1024 * 4, NULL, 15, NULL, 1);

    ESP_LOGI(TAG, "TCP 服务器初始化完成，端口：%d", LISTEN_PORT);
}