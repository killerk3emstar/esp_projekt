#include "joystick.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"
#include "driver/gpio.h"

static const char *TAG = "JOY";

// --- Piny joysticka na C3-Zero ---
#define JOY_SW_GPIO       GPIO_NUM_5
#define ADC_CH_THROTTLE   ADC_CHANNEL_0   // GPIO0 - os jazdy (przod/tyl)
#define ADC_CH_STEER      ADC_CHANNEL_1   // GPIO1 - os skretu (lewo/prawo)

#define DEAD_ZONE         150
#define JOY_MAX_POS       1580   // maks. odchylenie w strone +  (zmierzone ~1628)
#define JOY_MAX_NEG       2100   // maks. odchylenie w strone -  (zmierzone ~2167)
#define SENSITIVITY       100    // procent pelnego wychylenia (50=polowa, 100=pelna)

static adc_oneshot_unit_handle_t s_adc1;
static int s_center_throttle = 2048;
static int s_center_steer    = 2048;

void joystick_init(void)
{
    adc_oneshot_unit_init_cfg_t unit_cfg = { .unit_id = ADC_UNIT_1 };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &s_adc1));

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten    = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc1, ADC_CH_THROTTLE, &chan_cfg));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc1, ADC_CH_STEER, &chan_cfg));

    gpio_config_t btn = {
        .pin_bit_mask = (1ULL << JOY_SW_GPIO),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&btn));
}

// Autokalibracja srodka - usrednia 20 odczytow przy starcie.
void joystick_calibrate(void)
{
    int sx = 0, sy = 0;
    for (int i = 0; i < 20; i++) {
        int x = 0, y = 0;
        adc_oneshot_read(s_adc1, ADC_CH_THROTTLE, &x);
        adc_oneshot_read(s_adc1, ADC_CH_STEER, &y);
        sx += x; sy += y;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    s_center_throttle = sx / 20;
    s_center_steer    = sy / 20;
    ESP_LOGI(TAG, "Kalibracja: srodek THR=%d STEER=%d",
             s_center_throttle, s_center_steer);
}

// Deadzone + normalizacja do -100..100 + krzywa kwadratowa (miekki start).
static int16_t apply_deadzone(int raw, int center)
{
    int c = raw - center;
    if (c > -DEAD_ZONE && c < DEAD_ZONE) return 0;

    int sign  = (c > 0) ? 1 : -1;
    int abs_c = (c > 0) ? c : -c;
    abs_c -= DEAD_ZONE;

    int joy_max = (sign > 0) ? JOY_MAX_POS : JOY_MAX_NEG;
    int range   = joy_max - DEAD_ZONE;
    if (abs_c > range) abs_c = range;

    int norm   = abs_c * 100 / range;     // 0..100
    int curved = norm * norm / 100;       // 0..100, kwadratowa
    int out    = sign * curved * SENSITIVITY / 100;

    return (int16_t)out;
}

void joystick_read(control_packet_t *pkt)
{
    int thr_raw = 0, str_raw = 0;
    adc_oneshot_read(s_adc1, ADC_CH_THROTTLE, &thr_raw);
    adc_oneshot_read(s_adc1, ADC_CH_STEER, &str_raw);

    // Orientacja drazka: do przodu/w prawo = wartosc dodatnia (stad negacja).
    pkt->throttle = -apply_deadzone(thr_raw, s_center_throttle);
    pkt->steer    = -apply_deadzone(str_raw, s_center_steer);
    pkt->btn      = gpio_get_level(JOY_SW_GPIO);

    ESP_LOGD(TAG, "raw_thr=%4d(%+5d) raw_str=%4d(%+5d)",
             thr_raw, thr_raw - s_center_throttle,
             str_raw, str_raw - s_center_steer);
}
