#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "protocol.h"
#include "motors.h"
#include "lidar.h"
#include "comms.h"
#include "mqtt_telem.h"

static const char *TAG = "AUTO";

#define LIDAR_STOP_CM     50    // blokada jazdy do przodu ponizej tej odleglosci [cm]
#define CTRL_TIMEOUT_MS   300   // brak komendy przez tyle ms -> failsafe STOP
#define TELEM_PERIOD_MS   100   // co ile wysylac telemetrie do pilota

static volatile uint8_t s_flags = 0;  // TELEM_FLAG_* - stan dzielony do telemetrii

// Task sterujacy: czeka na komende, miksuje silniki, pilnuje failsafe i lidaru.
static void control_task(void *arg)
{
    control_packet_t pkt;
    while (1) {
        if (comms_recv_control(&pkt, pdMS_TO_TICKS(CTRL_TIMEOUT_MS))) {
            int throttle = pkt.throttle;   // -100..100
            int steer    = pkt.steer;
            uint8_t flags = 0;

            // Blokada jazdy do przodu przy przeszkodzie (cofanie dozwolone).
            if (throttle > 0 && lidar_get_cm() < LIDAR_STOP_CM) {
                throttle = 0;
                flags |= TELEM_FLAG_LIDAR;
            }

            motors_drive(throttle, steer);
            s_flags = flags;
        } else {
            // FAILSAFE: utrata lacza/pilota -> natychmiast stop.
            motors_stop();
            s_flags = TELEM_FLAG_FAILSAFE;
            ESP_LOGW(TAG, "failsafe: brak komendy %d ms, STOP", CTRL_TIMEOUT_MS);
        }
    }
}

// Task telemetrii: wysyla stan autka do pilota (ekranik / MQTT pozniej).
static void telemetry_task(void *arg)
{
    while (1) {
        int l = 0, r = 0;
        motors_get_speeds(&l, &r);

        telemetry_packet_t t = {
            .lidar_cm = (int16_t)lidar_get_cm(),
            .speed_l  = (int16_t)l,
            .speed_r  = (int16_t)r,
            .flags    = s_flags,
        };
        comms_send_telemetry(&t);   // ESP-NOW -> pilot
        mqtt_telem_publish(&t);     // MQTT (HiveMQ) -> PK/Auto, JSON

        vTaskDelay(pdMS_TO_TICKS(TELEM_PERIOD_MS));
    }
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    comms_init();
    mqtt_telem_init();   // klient MQTT laczy sie w tle gdy WiFi wstanie
    motors_init();
    lidar_init();
    lidar_start();

    xTaskCreate(control_task,   "ctrl",  4096, NULL, 6, NULL);
    xTaskCreate(telemetry_task, "telem", 3072, NULL, 4, NULL);

    ESP_LOGI(TAG, "=== AUTO start - diff drive + TF-Luna + failsafe ===");
}
