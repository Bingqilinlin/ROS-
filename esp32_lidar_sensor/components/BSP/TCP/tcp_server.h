#ifndef TCP_CLIENT_H
#define TCP_CLIENT_H


#include "bsp_system.h"

// 初始化TCP客户端任务
void tcp_server_init(void);

// 发送数据的接口
esp_err_t tcp_server_send(const uint8_t *data, size_t len);



#endif