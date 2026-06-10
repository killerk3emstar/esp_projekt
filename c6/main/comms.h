#pragma once
// Warstwa radiowa autka: WiFi (STA, bez power-save) + ESP-NOW.
// Odebrane komendy trafiaja do kolejki (zawsze najnowsza), telemetria
// wysylana jest do pilota, ktorego adres MAC poznajemy automatycznie
// z pierwszego odebranego pakietu (auto-pairing).
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "protocol.h"

void comms_init(void);

// Pobiera najnowsza komende. Zwraca false po uplywie timeout (failsafe).
bool comms_recv_control(control_packet_t *out, TickType_t timeout);

// Wysyla telemetrie do pilota (no-op dopoki nie poznano jego MAC).
void comms_send_telemetry(const telemetry_packet_t *t);
