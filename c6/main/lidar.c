#include "lidar.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_err.h"

static const char *TAG = "LIDAR";

// --- TF-Luna (UART1) ---
#define LIDAR_UART       UART_NUM_1
#define LIDAR_RX_GPIO    7    // TF-Luna TX -> ESP GPIO7
#define LIDAR_TX_GPIO    8    // TF-Luna RX -> ESP GPIO8
#define LIDAR_BAUD       115200

static volatile int32_t s_dist_cm = 9999;  // odczyt atomowy 32-bit

void lidar_init(void)
{
    uart_config_t cfg = {
        .baud_rate  = LIDAR_BAUD,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
    };
    ESP_ERROR_CHECK(uart_driver_install(LIDAR_UART, 512, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(LIDAR_UART, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(LIDAR_UART,
                                 LIDAR_TX_GPIO, LIDAR_RX_GPIO,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}

// Ramka TF-Luna: 0x59 0x59 DistL DistH AmpL AmpH TempL TempH CS
static void lidar_task(void *arg)
{
    uint8_t buf[9];
    int idx = 0;
    int no_data = 0;   // licznik kolejnych timeoutow (rate-limit logu)

    while (1) {
        uint8_t b;
        if (uart_read_bytes(LIDAR_UART, &b, 1, pdMS_TO_TICKS(20)) != 1) {
            if (++no_data >= 50) {  // ~1 s ciszy
                ESP_LOGW(TAG, "brak danych na UART");
                no_data = 0;
            }
            continue;
        }
        no_data = 0;

        if (idx == 0 && b != 0x59) continue;
        if (idx == 1 && b != 0x59) { idx = 0; continue; }

        buf[idx++] = b;
        if (idx < 9) continue;
        idx = 0;

        uint8_t cs = 0;
        for (int i = 0; i < 8; i++) cs += buf[i];
        if (cs != buf[8]) continue;

        s_dist_cm = (int32_t)(buf[2] | (buf[3] << 8));

        static int log_cnt = 0;
        if (++log_cnt >= 50) {
            ESP_LOGI(TAG, "%dcm", (int)s_dist_cm);
            log_cnt = 0;
        }
    }
}

void lidar_start(void)
{
    xTaskCreate(lidar_task, "lidar", 2048, NULL, 5, NULL);
}

int lidar_get_cm(void)
{
    return (int)s_dist_cm;
}
