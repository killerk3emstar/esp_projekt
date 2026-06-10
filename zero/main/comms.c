#include "comms.h"
#include <string.h>
#include "esp_log.h"
#include "esp_err.h"
#include "esp_wifi.h"
#include "esp_now.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "wifi_config.h"

static const char *TAG = "COMMS";

// --- MAC odbiorcy (auto C6) ---
static uint8_t s_peer_mac[6] = { 0x9C, 0x13, 0x9E, 0xCC, 0x34, 0x14 };

// Ostatnia telemetria z autka - dzielona z taskiem ekranu.
static portMUX_TYPE s_tlm_mux = portMUX_INITIALIZER_UNLOCKED;
static telemetry_packet_t s_tlm;
static volatile bool s_tlm_valid = false;

// Callback po wyslaniu - log tylko przy bledzie.
static void on_sent(const esp_now_send_info_t *info, esp_now_send_status_t status)
{
    if (status != ESP_NOW_SEND_SUCCESS) {
        ESP_LOGW(TAG, "wyslanie NIEUDANE");
    }
}

// Odbior telemetrii z autka
static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (len != sizeof(telemetry_packet_t)) {
        ESP_LOGW(TAG, "zla telemetria: %d B", len);
        return;
    }
    telemetry_packet_t t;
    memcpy(&t, data, sizeof(t));
    ESP_LOGI(TAG, "TELEM lidar=%dcm  L=%d R=%d  flags=0x%02X",
             t.lidar_cm, t.speed_l, t.speed_r, t.flags);

    portENTER_CRITICAL_ISR(&s_tlm_mux);
    s_tlm = t;
    s_tlm_valid = true;
    portEXIT_CRITICAL_ISR(&s_tlm_mux);
}

bool comms_get_telemetry(telemetry_packet_t *out)
{
    bool valid;
    portENTER_CRITICAL(&s_tlm_mux);
    valid = s_tlm_valid;
    if (valid) *out = s_tlm;
    portEXIT_CRITICAL(&s_tlm_mux);
    return valid;
}

// Pilot laczy sie z hotspotem tylko po to, by trzymac ten sam kanal co autko.
static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "WiFi rozlaczone, ponawiam...");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "WiFi OK - jestesmy na kanale hotspota");
    }
}

static void wifi_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL, NULL));

    wifi_config_t sta = {
        .sta = {
            .ssid     = WIFI_SSID,
            .password = WIFI_PASS,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    // Kanalu NIE wymuszamy - narzuca go hotspot; ESP-NOW podaza za nim.
}

void comms_init(void)
{
    wifi_init();

    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_send_cb(on_sent));
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));

    esp_now_peer_info_t peer = { 0 };
    memcpy(peer.peer_addr, s_peer_mac, 6);
    peer.channel = 0;   // 0 = biezacy kanal (ten, ktory narzucil hotspot)
    peer.ifidx   = WIFI_IF_STA;
    peer.encrypt = false;
    ESP_ERROR_CHECK(esp_now_add_peer(&peer));
}

void comms_send_control(const control_packet_t *pkt)
{
    esp_now_send(s_peer_mac, (const uint8_t *)pkt, sizeof(*pkt));
}
