/*
 * 死区测试：找出每个电机正向/反向的最小启动 PWM
 * 用法：在 app_main 的 init_ok=true 之前调用 deadzone_test()
 *       测试完毕后会自动打印结果，然后正常进入主程序
 */
#include "bsp_system.h"

// 每次递增后等待的时间（ms），确保电机有足够时间响应
#define STEP_DELAY_MS   80
// 从 PWM% 多少开始测
#define START_PWM       0
// 最大测到 PWM% 多少
#define MAX_PWM         50
// 编码器需要连续多少次检测到变化才确认"真的在转"
#define CONFIRM_COUNT    3

static const char *TAG = "DEADZONE";

/*
 * 测试单个电机单个方向，返回最小启动 PWM 百分比。
 * motor_id: 0=左轮, 1=右轮
 * direction: 1=正转, -1=反转
 * 返回: 能稳定转动的 PWM 百分比，如果到 MAX_PWM 都不转则返回 -1
 */
static int test_one_direction(int motor_id, int direction) {
    int64_t last_count = motor_get_total_count(motor_id);
    int confirm = 0;
    int pwm_pct = START_PWM;

    // 确保电机停止
    motor_drive(motor_id, 0);
    vTaskDelay(pdMS_TO_TICKS(200));

    for (pwm_pct = START_PWM + 1; pwm_pct <= MAX_PWM; pwm_pct++) {
        motor_drive(motor_id, pwm_pct * direction);

        vTaskDelay(pdMS_TO_TICKS(STEP_DELAY_MS));

        int64_t cur_count = motor_get_total_count(motor_id);
        int64_t delta = (direction > 0)
                        ? (cur_count - last_count)
                        : (last_count - cur_count);  // 反转时编码器递减

        if (delta > 0) {
            confirm++;
            if (confirm >= CONFIRM_COUNT) {
                motor_drive(motor_id, 0);
                return pwm_pct;
            }
        } else {
            confirm = 0;
        }

        last_count = cur_count;

        // 每 10 个点打一次日志
        if (pwm_pct % 10 == 0) {
            ESP_LOGI(TAG, "电机%d 方向%+d: PWM=%d%%, 编码器变化=%lld",
                     motor_id, direction, pwm_pct, delta);
        }
    }

    motor_drive(motor_id, 0);
    return -1;  // 没测到死区
}

void deadzone_test(void) {
    ESP_LOGI(TAG, "============================================");
    ESP_LOGI(TAG, "死区测试开始！请确保车轮悬空，可以自由转动");
    ESP_LOGI(TAG, "============================================");

    vTaskDelay(pdMS_TO_TICKS(1000));

    // 测试顺序：左轮正转、左轮反转、右轮正转、右轮反转
    struct {
        int motor_id;
        const char *name;
        int dir;
    } tests[] = {
        {0, "左轮 正转(前进)",  1},
        {0, "左轮 反转(后退)", -1},
        {1, "右轮 正转(前进)",  1},
        {1, "右轮 反转(后退)", -1},
    };

    int results[4] = {0};

    for (int i = 0; i < 4; i++) {
        ESP_LOGI(TAG, "--- 测试: %s ---", tests[i].name);
        results[i] = test_one_direction(tests[i].motor_id, tests[i].dir);
        vTaskDelay(pdMS_TO_TICKS(500));  // 间隔一下
    }

    // 打印汇总
    ESP_LOGI(TAG, "============================================");
    ESP_LOGI(TAG, "            死区测试结果汇总");
    ESP_LOGI(TAG, "============================================");
    for (int i = 0; i < 4; i++) {
        if (results[i] > 0) {
            uint32_t duty_val = (results[i] * 1023) / 100;
            ESP_LOGI(TAG, "%s: 最小启动 PWM = %d%% (占空比 %lu/1023)",
                     tests[i].name, results[i], duty_val);
        } else {
            ESP_LOGE(TAG, "%s: 在 %d%% 以内未检测到转动！", tests[i].name, MAX_PWM);
        }
    }

    // 给出建议的死区补偿值（取四个方向的最大值 + 安全裕量）
    int max_deadzone = 0;
    for (int i = 0; i < 4; i++) {
        if (results[i] > max_deadzone) max_deadzone = results[i];
    }
    int recommended = max_deadzone + 5;  // 加 5% 安全裕量
    if (recommended > 60) recommended = 60;

    ESP_LOGI(TAG, "============================================");
    ESP_LOGI(TAG, "建议死区补偿值: %d%% (PWM 占空比 ≈ %lu/1023)",
             recommended, (recommended * 1023UL) / 100);
    ESP_LOGI(TAG, "即 motor_drive 的 speed 参数 < %d 时电机不会动", max_deadzone);
    ESP_LOGI(TAG, "============================================");
}
