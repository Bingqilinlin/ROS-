#include "encoders.h"



// 2. 实例化两个编码器对象
static encoder_t g_encoders[2];

// --- 修正后的溢出回调函数 ---
static bool pcnt_on_reach(pcnt_unit_handle_t unit, const pcnt_watch_event_data_t *edata, void *user_ctx) {
    encoder_t *enc = (encoder_t *)user_ctx;
    // 修正点 1: 使用 watch_point_value
    enc->accum_count += edata->watch_point_value;
    return false;
}

// --- 修正后的初始化函数 ---
void motor_encoder_init(void) {
    // --- 电机 1 ---
    {
        printf("*******************************编码器初始化开始**************************************\n");
        pcnt_unit_config_t unit_config = {
            .high_limit = PCNT_LIMIT,
            .low_limit = -PCNT_LIMIT,
        };
        ESP_ERROR_CHECK(pcnt_new_unit(&unit_config, &g_encoders[0].unit));

        pcnt_glitch_filter_config_t filter_config = { .max_glitch_ns = 1000 };
        ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(g_encoders[0].unit, &filter_config));

        pcnt_chan_config_t chan_a_config = { .edge_gpio_num = MOTOR_1_MA_PIN, .level_gpio_num = MOTOR_1_MB_PIN };
        pcnt_channel_handle_t chan_a;
        ESP_ERROR_CHECK(pcnt_new_channel(g_encoders[0].unit, &chan_a_config, &chan_a));
        
        pcnt_chan_config_t chan_b_config = { .edge_gpio_num = MOTOR_1_MB_PIN, .level_gpio_num = MOTOR_1_MA_PIN };
        pcnt_channel_handle_t chan_b;
        ESP_ERROR_CHECK(pcnt_new_channel(g_encoders[0].unit, &chan_b_config, &chan_b));

        // 修正点 2: 使用 PCNT_CHANNEL_ 前缀
        ESP_ERROR_CHECK(pcnt_channel_set_edge_action(chan_a, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE));
        ESP_ERROR_CHECK(pcnt_channel_set_level_action(chan_a, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));
        ESP_ERROR_CHECK(pcnt_channel_set_edge_action(chan_b, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE));
        ESP_ERROR_CHECK(pcnt_channel_set_level_action(chan_b, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));

        ESP_ERROR_CHECK(pcnt_unit_add_watch_point(g_encoders[0].unit, PCNT_LIMIT));
        ESP_ERROR_CHECK(pcnt_unit_add_watch_point(g_encoders[0].unit, -PCNT_LIMIT));
        
        pcnt_event_callbacks_t cbs = { .on_reach = pcnt_on_reach };
        ESP_ERROR_CHECK(pcnt_unit_register_event_callbacks(g_encoders[0].unit, &cbs, &g_encoders[0]));

        ESP_ERROR_CHECK(pcnt_unit_enable(g_encoders[0].unit));
        // 修正点 3: 使用 pcnt_unit_clear_count
        ESP_ERROR_CHECK(pcnt_unit_clear_count(g_encoders[0].unit));
        ESP_ERROR_CHECK(pcnt_unit_start(g_encoders[0].unit));
        g_encoders[0].accum_count = 0;
    }

    // --- 电机 2 ---
    {
        pcnt_unit_config_t unit_config = { .high_limit = PCNT_LIMIT, .low_limit = -PCNT_LIMIT };
        ESP_ERROR_CHECK(pcnt_new_unit(&unit_config, &g_encoders[1].unit));

        pcnt_glitch_filter_config_t filter_config = { .max_glitch_ns = 1000 };
        ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(g_encoders[1].unit, &filter_config));

        pcnt_chan_config_t chan_a_config = { .edge_gpio_num = MOTOR_2_MA_PIN, .level_gpio_num = MOTOR_2_MB_PIN };
        pcnt_channel_handle_t chan_a;
        ESP_ERROR_CHECK(pcnt_new_channel(g_encoders[1].unit, &chan_a_config, &chan_a));
        
        pcnt_chan_config_t chan_b_config = { .edge_gpio_num = MOTOR_2_MB_PIN, .level_gpio_num = MOTOR_2_MA_PIN };
        pcnt_channel_handle_t chan_b;
        ESP_ERROR_CHECK(pcnt_new_channel(g_encoders[1].unit, &chan_b_config, &chan_b));

        // 修正点 2 同上
        ESP_ERROR_CHECK(pcnt_channel_set_edge_action(chan_a, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE));
        ESP_ERROR_CHECK(pcnt_channel_set_level_action(chan_a, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));
        ESP_ERROR_CHECK(pcnt_channel_set_edge_action(chan_b, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE));
        ESP_ERROR_CHECK(pcnt_channel_set_level_action(chan_b, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));

        ESP_ERROR_CHECK(pcnt_unit_add_watch_point(g_encoders[1].unit, PCNT_LIMIT));
        ESP_ERROR_CHECK(pcnt_unit_add_watch_point(g_encoders[1].unit, -PCNT_LIMIT));
        
        pcnt_event_callbacks_t cbs = { .on_reach = pcnt_on_reach };
        ESP_ERROR_CHECK(pcnt_unit_register_event_callbacks(g_encoders[1].unit, &cbs, &g_encoders[1]));

        ESP_ERROR_CHECK(pcnt_unit_enable(g_encoders[1].unit));
        ESP_ERROR_CHECK(pcnt_unit_clear_count(g_encoders[1].unit));
        ESP_ERROR_CHECK(pcnt_unit_start(g_encoders[1].unit));
        g_encoders[1].accum_count = 0;

        printf("*******************************编码器初始化完成**************************************\n");
    }
}

int64_t motor_get_total_count(uint8_t motor_id) {

    if (motor_id >= 2) return 0;
    int cur_val = 0;
    pcnt_unit_get_count(g_encoders[motor_id].unit, &cur_val);
    return g_encoders[motor_id].accum_count + cur_val;
}