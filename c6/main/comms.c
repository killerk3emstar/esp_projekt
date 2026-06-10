#include "comms.h"
#include <string.h>
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_wifi.h"
#include "esp_now.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "wifi_config.h"

static const char *TAG = "COMMS";

static QueueHandle_t s_ctrl_q;             // dlugosc 1 - trzymamy najnowsza komende
static uint8_t  s_peer_mac[6];             // MAC pilota (poznany z odbioru)
static volatile bool s_peer_pending = false;  // mamy MAC, peer jeszcze nie dodany
static volatile bool s_peer_known   = false;  // peer dodany, mozna wysylac

// Callback ESP-NOW - tylko walidacja + przekazanie. Zadnej ciezkiej pracy.
static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (len != sizeof(control_packet_t)) {
        ESP_LOGW(TAG, "zly rozmiar pakietu: %d", len);
        return;
    }

    if (!s_peer_known && !s_peer_pending) {
        memcpy(s_peer_mac, info->src_addr, 6);
        s_peer_pending = true;   // peer dodamy poza callbackiem (telemetry_task)
    }

    control_packet_t pkt;
    memcpy(&pkt, data, sizeof(pkt));
    xQueueOverwrite(s_ctrl_q, &pkt);
}

// Zdarzenia WiFi/IP: utrzymujemy polaczenie z AP (potrzebne do MQTT).
// Po DISCONNECTED probujemy laczyc sie ponownie, po GOT_IP logujemy adres.
static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "WiFi rozlaczone, ponawiam...");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = (ip_event_got_ip_t *)data;
        uint8_t ch = 0;
        wifi_second_chan_t sec;
        esp_wifi_get_channel(&ch, &sec);
        ESP_LOGI(TAG, "WiFi OK, IP=" IPSTR ", kanal=%u", IP2STR(&e->ip_info.ip), ch);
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
    // Bez power-save - inaczej gubimy pakiety ESP-NOW.
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    // UWAGA: kanalu NIE ustawiamy na sztywno - po polaczeniu z AP narzuca go
    // router. AP musi byc na ESPNOW_CHANNEL (1), bo pilot ma ten kanal na stale.
}

void comms_init(void)
{
    s_ctrl_q = xQueueCreate(1, sizeof(control_packet_t));

    wifi_init();

    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));
}

bool comms_recv_control(control_packet_t *out, TickType_t timeout)
{
    return xQueueReceive(s_ctrl_q, out, timeout) == pdTRUE;
}

void comms_send_telemetry(const telemetry_packet_t *t)
{
    // Auto-pairing: dodaj peera dopiero gdy znamy MAC pilota (poza callbackiem).
    if (!s_peer_known) {
        if (!s_peer_pending) return;   // nikt jeszcze nie napisal
        esp_now_peer_info_t peer = { 0 };
        memcpy(peer.peer_addr, s_peer_mac, 6);
        peer.channel = 0;   // 0 = biezacy kanal (ten, ktory narzucil AP)
        peer.ifidx   = WIFI_IF_STA;
        peer.encrypt = false;
        if (esp_now_add_peer(&peer) != ESP_OK) return;
        s_peer_known = true;
        ESP_LOGI(TAG, "sparowano z pilotem %02X:%02X:%02X:%02X:%02X:%02X",
                 s_peer_mac[0], s_peer_mac[1], s_peer_mac[2],
                 s_peer_mac[3], s_peer_mac[4], s_peer_mac[5]);
    }

    esp_now_send(s_peer_mac, (const uint8_t *)t, sizeof(*t));
}
