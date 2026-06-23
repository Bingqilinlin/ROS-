#include "tcp_server.h"


#define LISTEN_PORT         30000
#define KEEPALIVE_IDLE      5
#define KEEPALIVE_INTERVAL  2
#define KEEPALIVE_COUNT     3

#define TCP_RX_BUF_SIZE     512     // TCP→UART 接收缓冲
#define SEND_TIMEOUT_US     50000   // send() 最大阻塞时间：50ms

static const char *TAG = "TCP_SERVER";

static int  s_listen_sock  = -1;
static int  s_client_sock  = -1;
static volatile bool s_connected = false;
static SemaphoreHandle_t s_send_mutex = NULL;

/* ------------------------------------------------------------------ */
/*  内部工具函数                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief 关闭并清理客户端 socket
 */
static void close_client_socket(void)
{
    if (s_client_sock != -1) {
        ESP_LOGW(TAG, "Closing client socket %d", s_client_sock);
        shutdown(s_client_sock, SHUT_RDWR);   // 先 shutdown，让阻塞 recv/send 立即返回
        close(s_client_sock);
        s_client_sock = -1;
    }
    s_connected = false;
}

/**
 * @brief 对新接受的 socket 做统一的参数配置
 *        - 禁用 Nagle（TCP_NODELAY）：让小包立即发出，降低雷达数据延迟
 *        - 设置 send 超时：防止网络抖动时 send() 长时间持锁
 *        - 开启 KeepAlive：及时感知断连
 */
static void configure_client_socket(int sock)
{
    /* ① 禁用 Nagle 算法 —— 最关键的延迟优化 */
    int nodelay = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

    /* ② send() 超时，防止阻塞持锁 */
    struct timeval snd_tv = {
        .tv_sec  = 0,
        .tv_usec = SEND_TIMEOUT_US,
    };
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &snd_tv, sizeof(snd_tv));

    /* ③ recv() 超时（TCP→UART 方向），避免 recv 无限阻塞 */
    struct timeval rcv_tv = {
        .tv_sec  = 0,
        .tv_usec = 5000,   // 5ms，轮询间隔
    };
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &rcv_tv, sizeof(rcv_tv));

    /* ④ TCP KeepAlive */
    int keepAlive    = 1;
    int keepIdle     = KEEPALIVE_IDLE;
    int keepInterval = KEEPALIVE_INTERVAL;
    int keepCount    = KEEPALIVE_COUNT;
    setsockopt(sock, SOL_SOCKET,  SO_KEEPALIVE,  &keepAlive,    sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPIDLE,  &keepIdle,     sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPINTVL, &keepInterval, sizeof(int));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPCNT,   &keepCount,    sizeof(int));
}

/* ------------------------------------------------------------------ */
/*  TCP → UART 转发任务（上位机命令 → 雷达）                             */
/* ------------------------------------------------------------------ */

/**
 * @brief 单独的任务只负责 TCP→UART 方向，与发送路径完全解耦
 *        这样 TCP 接收延迟不会影响 UART→TCP 的高频发送路径
 */
static void tcp_to_uart_task(void *pvParameters)
{
    uint8_t buf[TCP_RX_BUF_SIZE];

    ESP_LOGI(TAG, "TCP→UART forward task started");

    while (s_connected && s_client_sock != -1) {
        int len = recv(s_client_sock, buf, sizeof(buf), 0);

        if (len > 0) {
            /* 上位机发来的控制命令，转发给雷达 */
            uart_write_bytes(UART_NUM_1, buf, len);
            ESP_LOGD(TAG, "TCP→UART: forwarded %d bytes", len);
        } else if (len == 0) {
            /* 对端主动关闭连接 */
            ESP_LOGW(TAG, "TCP→UART: client closed connection");
            s_connected = false;
            break;
        } else {
            /* errno == EAGAIN / EWOULDBLOCK：recv 超时，正常继续 */
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                ESP_LOGW(TAG, "TCP→UART: recv error errno=%d", errno);
                s_connected = false;
                break;
            }
        }
    }

    ESP_LOGI(TAG, "TCP→UART forward task exiting");
    vTaskDelete(NULL);
}

/* ------------------------------------------------------------------ */
/*  TCP Server 主任务                                                   */
/* ------------------------------------------------------------------ */

static void tcp_server_task(void *pvParameters)
{
    struct sockaddr_in dest_addr = {
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_family      = AF_INET,
        .sin_port        = htons(LISTEN_PORT),
    };

    while (1) {
        /* ---- 创建监听 socket ---- */
        s_listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
        if (s_listen_sock < 0) {
            ESP_LOGE(TAG, "socket() failed: errno %d", errno);
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        int opt = 1;
        setsockopt(s_listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        if (bind(s_listen_sock, (struct sockaddr *)&dest_addr, sizeof(dest_addr)) != 0) {
            ESP_LOGE(TAG, "bind() failed: errno %d", errno);
            close(s_listen_sock);
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        if (listen(s_listen_sock, 1) != 0) {
            ESP_LOGE(TAG, "listen() failed: errno %d", errno);
            close(s_listen_sock);
            continue;
        }

        ESP_LOGI(TAG, "TCP Server listening on port %d", LISTEN_PORT);

        /* ---- 接受连接循环 ---- */
        while (1) {
            struct sockaddr_storage source_addr;
            socklen_t addr_len = sizeof(source_addr);

            int sock = accept(s_listen_sock, (struct sockaddr *)&source_addr, &addr_len);
            if (sock < 0) {
                ESP_LOGE(TAG, "accept() failed: errno %d", errno);
                break;  // 跳出到外层，重建 listen socket
            }

            /* 打印客户端 IP */
            char addr_str[32];
            inet_ntoa_r(((struct sockaddr_in *)&source_addr)->sin_addr,
                        addr_str, sizeof(addr_str));
            ESP_LOGI(TAG, "Client connected: %s", addr_str);

            /* 配置 socket 参数（Nagle、超时、KeepAlive） */
            configure_client_socket(sock);

            s_client_sock = sock;
            s_connected   = true;

            /* 启动 TCP→UART 转发子任务 */
            TaskHandle_t fwd_task_handle = NULL;
            xTaskCreatePinnedToCore(tcp_to_uart_task,
                                    "tcp_to_uart",
                                    1024 * 4,
                                    NULL,
                                    9,                  // 优先级略低于发送路径
                                    &fwd_task_handle,
                                    1);

            /* 等待连接断开（s_connected 由子任务或 send 失败置 false） */
            while (s_connected) {
                vTaskDelay(pdMS_TO_TICKS(100));  // 主任务只做监控，不轮询数据
            }

            /* 清理：关闭 socket，子任务会自己退出 */
            close_client_socket();

            /* 等待子任务退出，避免访问已释放资源 */
            if (fwd_task_handle != NULL) {
                vTaskDelay(pdMS_TO_TICKS(50));
            }

            ESP_LOGI(TAG, "Client disconnected, waiting for next connection...");
        }

        /* 重建 listen socket */
        if (s_listen_sock != -1) {
            close(s_listen_sock);
            s_listen_sock = -1;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  对外接口                                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief 供 lidar_data_processing_task 调用，将雷达数据发往上位机
 *
 *  - 持锁保护并发安全
 *  - send() 已设置 50ms 超时，不会因网络抖动长时间阻塞
 *  - 写完整数据（处理短写）
 */
esp_err_t tcp_server_send(const uint8_t *data, size_t len)
{
    if (!s_connected || s_client_sock < 0 || data == NULL || len == 0) {
        return ESP_FAIL;
    }

    if (xSemaphoreTake(s_send_mutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        /* 10ms 内拿不到锁，说明发送端已经堵住，直接丢弃本帧 */
        ESP_LOGW(TAG, "send mutex timeout, dropping %d bytes", len);
        return ESP_ERR_TIMEOUT;
    }

    esp_err_t ret = ESP_OK;
    int to_write  = (int)len;

    while (to_write > 0) {
        int written = send(s_client_sock,
                           data + (len - to_write),
                           to_write,
                           0);
        if (written < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                /* send 缓冲区暂时满，等一下再试（超时由 SO_SNDTIMEO 控制） */
                ESP_LOGW(TAG, "send buffer full, retrying...");
                continue;
            }
            ESP_LOGE(TAG, "send() failed: errno %d", errno);
            s_connected = false;   // 触发重连流程
            ret = ESP_FAIL;
            break;
        }
        to_write -= written;
    }

    xSemaphoreGive(s_send_mutex);
    return ret;
}

/**
 * @brief 查询当前是否有客户端连接
 */
bool tcp_server_is_connected(void)
{
    return s_connected;
}

/**
 * @brief 初始化并启动 TCP Server
 */
void tcp_server_init(void)
{
    s_send_mutex = xSemaphoreCreateMutex();
    configASSERT(s_send_mutex != NULL);

    xTaskCreatePinnedToCore(tcp_server_task,
                            "tcp_server_task",
                            1024 * 6,
                            NULL,
                            10,
                            NULL,
                            1);   // 与 lidar task 同核，减少核间通信开销

    ESP_LOGI(TAG, "TCP 服务器初始化完成，端口 %d", LISTEN_PORT);
}