#include "motors.h"
#include "driver/ledc.h"
#include "driver/gpio.h"
#include "esp_err.h"

// --- Silnik lewy (L298N IN3/IN4 -> OUT3/OUT4) ---
#define MOTOR_L_INA      4
#define MOTOR_L_INB      5
#define MOTOR_L_EN       6
#define MOTOR_L_CHANNEL  LEDC_CHANNEL_1

// --- Silnik prawy (L298N IN1/IN2 -> OUT1/OUT2) ---
#define MOTOR_R_INA      22
#define MOTOR_R_INB      21
#define MOTOR_R_EN       23
#define MOTOR_R_CHANNEL  LEDC_CHANNEL_2

// --- Wspolne ustawienia PWM ---
#define MOTOR_FREQ_HZ    1000
#define MOTOR_TIMER      LEDC_TIMER_1
#define MOTOR_RES        LEDC_TIMER_10_BIT
#define MOTOR_MAX_DUTY   1023

// Korekcja mocy silnikow: 0-100
#define MOTOR_L_PCT      100
#define MOTOR_R_PCT      100

static int s_speed_l = 0;   // ostatnie duty (+/-) dla telemetrii
static int s_speed_r = 0;

void motors_init(void)
{
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << MOTOR_L_INA) | (1ULL << MOTOR_L_INB) |
                        (1ULL << MOTOR_R_INA) | (1ULL << MOTOR_R_INB),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io));
    gpio_set_level(MOTOR_L_INA, 0);
    gpio_set_level(MOTOR_L_INB, 0);
    gpio_set_level(MOTOR_R_INA, 0);
    gpio_set_level(MOTOR_R_INB, 0);

    ledc_timer_config_t timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .timer_num       = MOTOR_TIMER,
        .duty_resolution = MOTOR_RES,
        .freq_hz         = MOTOR_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    ledc_channel_config_t ch_l = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = MOTOR_L_CHANNEL,
        .timer_sel  = MOTOR_TIMER,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = MOTOR_L_EN,
        .duty       = 0,
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_l));

    ledc_channel_config_t ch_r = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = MOTOR_R_CHANNEL,
        .timer_sel  = MOTOR_TIMER,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = MOTOR_R_EN,
        .duty       = 0,
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_r));
}

// Ustawia kierunek (mostek H) + duty PWM jednego silnika.
static void motor_set(ledc_channel_t ch, int in_a, int in_b, int speed)
{
    int duty;
    if (speed > 0) {
        gpio_set_level(in_a, 1);
        gpio_set_level(in_b, 0);
        duty = speed > MOTOR_MAX_DUTY ? MOTOR_MAX_DUTY : speed;
    } else if (speed < 0) {
        gpio_set_level(in_a, 0);
        gpio_set_level(in_b, 1);
        duty = (-speed) > MOTOR_MAX_DUTY ? MOTOR_MAX_DUTY : -speed;
    } else {
        gpio_set_level(in_a, 0);
        gpio_set_level(in_b, 0);
        duty = 0;
    }
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);
}

void motors_drive(int throttle, int steer)
{
    // -100..100 -> -MAX..MAX
    int t = throttle * MOTOR_MAX_DUTY / 100;
    int s = steer    * MOTOR_MAX_DUTY / 100;

    int speed_l = (t - s) * MOTOR_L_PCT / 100;
    int speed_r = (t + s) * MOTOR_R_PCT / 100;

    if (speed_l >  MOTOR_MAX_DUTY) speed_l =  MOTOR_MAX_DUTY;
    if (speed_l < -MOTOR_MAX_DUTY) speed_l = -MOTOR_MAX_DUTY;
    if (speed_r >  MOTOR_MAX_DUTY) speed_r =  MOTOR_MAX_DUTY;
    if (speed_r < -MOTOR_MAX_DUTY) speed_r = -MOTOR_MAX_DUTY;

    motor_set(MOTOR_L_CHANNEL, MOTOR_L_INA, MOTOR_L_INB, speed_l);
    motor_set(MOTOR_R_CHANNEL, MOTOR_R_INA, MOTOR_R_INB, speed_r);

    s_speed_l = speed_l;
    s_speed_r = speed_r;
}

void motors_stop(void)
{
    motor_set(MOTOR_L_CHANNEL, MOTOR_L_INA, MOTOR_L_INB, 0);
    motor_set(MOTOR_R_CHANNEL, MOTOR_R_INA, MOTOR_R_INB, 0);
    s_speed_l = 0;
    s_speed_r = 0;
}

void motors_get_speeds(int *left, int *right)
{
    if (left)  *left  = s_speed_l;
    if (right) *right = s_speed_r;
}
