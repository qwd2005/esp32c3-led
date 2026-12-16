/*
 * ESP32-C3 LEDC PWM 呼吸灯
 *
 * LED 接在 GPIO8，PWM 占空比按正弦曲线变化并做 Gamma 校正，
 * 使亮度变化符合人眼感知，形成平滑的呼吸效果。
 */

#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "esp_err.h"
#include "esp_log.h"

#define LED_GPIO            GPIO_NUM_8
#define LED_ACTIVE_LEVEL    1               /* 1: 高电平点亮；0: 低电平点亮（共阳极 LED 接法） */

#define LEDC_MODE           LEDC_LOW_SPEED_MODE
#define LEDC_TIMER          LEDC_TIMER_0
#define LEDC_CHANNEL        LEDC_CHANNEL_0
#define LEDC_DUTY_RES       LEDC_TIMER_13_BIT
#define LEDC_FREQ_HZ        5000

#define DUTY_MAX            ((1u << 13) - 1)
#define BREATH_STEP_MS      10              /* 每步刷新间隔 */
#define BREATH_STEPS        200             /* 一个完整呼吸周期(暗->亮->暗)约 2 s */
#define GAMMA               2.2f            /* 亮度感知校正系数 */

static const char *TAG = "breath_led";

static void led_pwm_init(void)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode      = LEDC_MODE,
        .timer_num       = LEDC_TIMER,
        .duty_resolution = LEDC_DUTY_RES,
        .freq_hz         = LEDC_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    ledc_channel_config_t ch_cfg = {
        .gpio_num   = LED_GPIO,
        .speed_mode = LEDC_MODE,
        .channel    = LEDC_CHANNEL,
        .timer_sel  = LEDC_TIMER,
        .duty       = LED_ACTIVE_LEVEL ? 0 : DUTY_MAX,   /* 启动时熄灭 */
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));
}

/* level: 0.0 ~ 1.0，对应熄灭到最亮 */
static void set_brightness(float level)
{
    uint32_t duty = (uint32_t)(level * DUTY_MAX + 0.5f);
    if (!LED_ACTIVE_LEVEL) {
        duty = DUTY_MAX - duty;
    }

    ESP_ERROR_CHECK(ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_MODE, LEDC_CHANNEL));
}

void app_main(void)
{
    ESP_LOGI(TAG, "PWM breathing LED on GPIO%d (%d Hz, %d-bit, active %s)",
             LED_GPIO, LEDC_FREQ_HZ, (int)LEDC_DUTY_RES,
             LED_ACTIVE_LEVEL ? "high" : "low");
    led_pwm_init();

    while (1) {
        for (int i = 0; i < BREATH_STEPS; i++) {
            float phase = (float)i / BREATH_STEPS;          /* 0 -> 1 */
            float wave  = sinf(phase * 3.14159265f);        /* 0 -> 1 -> 0 */
            set_brightness(powf(wave, GAMMA));
            vTaskDelay(pdMS_TO_TICKS(BREATH_STEP_MS));
        }
    }
}
