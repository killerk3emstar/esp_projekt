#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/ledc.h"

static const char *TAG = "SERVO_TEST";

#define SERVO_GPIO      8
#define SERVO_FREQ_HZ   50
#define SERVO_TIMER     LEDC_TIMER_0
#define SERVO_CHANNEL   LEDC_CHANNEL_0
#define SERVO_RES       LEDC_TIMER_14_BIT
#define SERVO_MIN_DUTY  819
#define SERVO_MAX_DUTY  1638

static uint32_t angle_to_duty(int angle)
{
    if (angle < 0)   angle = 0;
    if (angle > 180) angle = 180;
    return SERVO_MIN_DUTY + ((SERVO_MAX_DUTY - SERVO_MIN_DUTY) * angle) / 180;
}

static void servo_set_angle(int angle)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, SERVO_CHANNEL, angle_to_duty(angle));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, SERVO_CHANNEL);
    ESP_LOGI(TAG, "Kat: %3d stopni  (duty=%lu)", angle, (unsigned long)angle_to_duty(angle));
}

static void servo_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .timer_num       = SERVO_TIMER,
        .duty_resolution = SERVO_RES,
        .freq_hz         = SERVO_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    ledc_channel_config_t channel = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = SERVO_CHANNEL,
        .timer_sel  = SERVO_TIMER,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = SERVO_GPIO,
        .duty       = 0,
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
}

void app_main(void)
{
    servo_init();

    ESP_LOGI(TAG, "=== TEST SERWA START ===");

    // 1. Srodek - tu powinien byc fizyczny srodek serwa
    ESP_LOGI(TAG, "--- SRODEK (90 stopni) ---");
    servo_set_angle(90);
    vTaskDelay(pdMS_TO_TICKS(2000));

    // 2. Pelne lewo
    ESP_LOGI(TAG, "--- LEWO (0 stopni) ---");
    servo_set_angle(0);
    vTaskDelay(pdMS_TO_TICKS(1500));

    // 3. Pelne prawo
    ESP_LOGI(TAG, "--- PRAWO (180 stopni) ---");
    servo_set_angle(180);
    vTaskDelay(pdMS_TO_TICKS(1500));

    // 4. Powrot na srodek - gotowe do montazu w autku
    ESP_LOGI(TAG, "--- SRODEK (90 stopni) ---");
    servo_set_angle(91);
    ESP_LOGI(TAG, "=== Serwo na srodku - gotowe do montazu ===");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
