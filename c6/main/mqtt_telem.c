#include "mqtt_telem.h"
#include <stdio.h>
#include "esp_log.h"
#include "mqtt_client.h"
#include "wifi_config.h"

static const char *TAG = "MQTT";

static esp_mqtt_client_handle_t s_client;
static volatile bool s_connected = false;   // ustawiane w event handlerze

static void mqtt_event_handler(void *args, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        s_connected = true;
        ESP_LOGI(TAG, "polaczono z brokerem, publikuje na '%s'", MQTT_TOPIC);
        break;
    case MQTT_EVENT_DISCONNECTED:
        s_connected = false;
        ESP_LOGW(TAG, "rozlaczono z brokerem");
        break;
    case MQTT_EVENT_ERROR:
        ESP_LOGW(TAG, "blad MQTT");
        break;
    default:
        break;
    }
}

void mqtt_telem_init(void)
{
    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
    };
    s_client = esp_mqtt_client_init(&cfg);
    if (!s_client) {
        ESP_LOGE(TAG, "nie udalo sie utworzyc klienta MQTT");
        return;
    }
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    // Start nie blokuje - klient laczy sie w tle gdy WiFi bedzie gotowe.
    esp_mqtt_client_start(s_client);
}

void mqtt_telem_publish(const telemetry_packet_t *t)
{
    if (!s_connected) return;   // jeszcze nie ma polaczenia z brokerem

    char payload[160];
    int n = snprintf(payload, sizeof(payload),
        "{\"lidar_cm\":%d,\"speed_l\":%d,\"speed_r\":%d,"
        "\"flags\":%u,\"obstacle\":%s,\"failsafe\":%s}",
        t->lidar_cm, t->speed_l, t->speed_r, t->flags,
        (t->flags & TELEM_FLAG_LIDAR)    ? "true" : "false",
        (t->flags & TELEM_FLAG_FAILSAFE) ? "true" : "false");

    if (n < 0 || n >= (int)sizeof(payload)) {
        ESP_LOGW(TAG, "JSON za dlugi, pomijam");
        return;
    }

    // QoS 0, bez retain - telemetria leci na biezaco (10 Hz).
    esp_mqtt_client_publish(s_client, MQTT_TOPIC, payload, n, 0, 0);
}
