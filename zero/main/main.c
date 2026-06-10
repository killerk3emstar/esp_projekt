#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "protocol.h"
#include "joystick.h"
#include "comms.h"
#include "oled.h"

static const char *TAG = "PILOT";

#define TX_PERIOD_MS      50    // 20 razy na sekunde
#define SCREEN_PERIOD_MS  100   // odswiezanie ekranu

// --- layout ekranu (128x64) ---
// Lewa polowa: 2 pionowe paski mocy silnikow (gora=przod, dol=tyl).
// Prawa polowa: odleglosc od przeszkody w cm.
#define BAR_TOP     2
#define BAR_BOT     54
#define BAR_MID     ((BAR_TOP + BAR_BOT) / 2)   // linia zera (0 mocy)
#define BAR_MAXH    (BAR_MID - BAR_TOP)          // maks. dlugosc paska w jedna strone
#define BAR_W       16
#define BAR_L_X     8                            // pasek lewego silnika
#define BAR_R_X     32                           // pasek prawego silnika
#define SPEED_MAX   1023                         // zakres duty z protokolu

// Rysuje jeden pasek: v>0 rosnie w gore (przod), v<0 w dol (tyl).
static void draw_bar(int x, int v)
{
    // ramka + linia zera
    oled_fill_rect(x, BAR_TOP, BAR_W, 1, true);
    oled_fill_rect(x, BAR_BOT, BAR_W, 1, true);
    oled_fill_rect(x, BAR_TOP, 1, BAR_BOT - BAR_TOP, true);
    oled_fill_rect(x + BAR_W - 1, BAR_TOP, 1, BAR_BOT - BAR_TOP, true);
    oled_fill_rect(x, BAR_MID, BAR_W, 1, true);

    int h = v * BAR_MAXH / SPEED_MAX;
    if (h >  BAR_MAXH) h =  BAR_MAXH;
    if (h < -BAR_MAXH) h = -BAR_MAXH;

    if (h > 0)      oled_fill_rect(x + 2, BAR_MID - h, BAR_W - 4, h, true);   // przod
    else if (h < 0) oled_fill_rect(x + 2, BAR_MID, BAR_W - 4, -h, true);      // tyl
}

static void screen_task(void *arg)
{
    oled_init();
    telemetry_packet_t t;

    while (1) {
        oled_clear();

        if (comms_get_telemetry(&t)) {
            draw_bar(BAR_L_X, t.speed_l);
            draw_bar(BAR_R_X, t.speed_r);
            oled_draw_text(BAR_L_X + 5,  BAR_BOT + 3, "L", 1);
            oled_draw_text(BAR_R_X + 5,  BAR_BOT + 3, "R", 1);

            char buf[8];
            snprintf(buf, sizeof(buf), "%d", t.lidar_cm);
            oled_draw_text(66, 16, buf, 2);    // duza liczba
            oled_draw_text(66, 44, "cm", 1);
        } else {
            oled_draw_text(20, 28, "- - -", 1);   // brak telemetrii
        }

        oled_flush();
        vTaskDelay(pdMS_TO_TICKS(SCREEN_PERIOD_MS));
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
    joystick_init();

    ESP_LOGI(TAG, "=== PILOT start - trzymaj joystick w spoczynku ===");
    joystick_calibrate();

    xTaskCreate(screen_task, "screen", 4096, NULL, 3, NULL);

    while (1) {
        control_packet_t pkt;
        joystick_read(&pkt);
        comms_send_control(&pkt);

        ESP_LOGI(TAG, "TX  throttle=%4d  steer=%4d  btn=%d",
                 pkt.throttle, pkt.steer, pkt.btn);

        vTaskDelay(pdMS_TO_TICKS(TX_PERIOD_MS));
    }
}
